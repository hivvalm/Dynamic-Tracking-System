#include "balltracker.h"
#include "balldetectorworker.h"
#include <QDebug>
#include <algorithm>
BallTracker::BallTracker(QObject *parent) : QObject(parent)
{
    // CRITICAL: Teach Qt how to pass cv::Mat between threads safely
    qRegisterMetaType<cv::Mat>("cv::Mat");

    // 1. Create worker WITHOUT a parent
    m_worker = new BallDetectorWorker();

    // 2. Move worker to background thread
    m_worker->moveToThread(&m_inferenceThread);

    // 3. Connect cross-thread signals and slots
    connect(this, &BallTracker::requestInference,
            m_worker, &BallDetectorWorker::processFrame);

    connect(m_worker, &BallDetectorWorker::detectionDone,
            this, &BallTracker::onDetectionDone);

    // 4. Ensure worker is deleted when thread stops
    connect(&m_inferenceThread, &QThread::finished,
            m_worker, &QObject::deleteLater);

    // 5. Start the background loop
    m_inferenceThread.start();
}

BallTracker::~BallTracker()
{
    // Safely shut down the background thread
    m_inferenceThread.quit();
    m_inferenceThread.wait();
}

void BallTracker::onVideoFrameChanged(const QVideoFrame &frame)
{
    // If the GPU is still busy with the last frame, DROP this frame immediately.
    if (m_isProcessing.load()) {
        return;
    }

    // Lock the gate so future frames get dropped
    m_isProcessing.store(true);

    // Convert and send to background thread
    cv::Mat matFrame = frameToMat(frame);
    emit requestInference(matFrame);
}

void BallTracker::onDetectionDone(float x, float y, float radius, float frameWidth, float frameHeight)
{
    // 1. Unlock the gate so the camera can send the next frame
    m_isProcessing.store(false);

    // 2. Evaluate the detection
    if (x >= 0.0f && y >= 0.0f) {
        // TARGET ACQUIRED
        m_missedFrames = 0; // Reset patience counter

        // Update temporal memory with latest coordinates
        m_lastX = x;
        m_lastY = y;
        m_lastRadius = radius;

        // Broadcast coordinates to QML UI Reticle
        emit targetUpdated(m_lastX, m_lastY, m_lastRadius, frameWidth, frameHeight, true);

        // --- SERVO P-CONTROLLER MATH ---
        float frameCenterX = frameWidth / 2.0f;
        float frameCenterY = frameHeight / 2.0f;

        float errorX = x - frameCenterX;
        float errorY = y - frameCenterY;

        // Proportional gain for smooth, decelerated tracking
        float kpPan = 0.008f;
        float kpTilt = 0.008f;

        // Deadzone (in pixels): Target must move outside this radius before motors engage
        float deadzone = 40.0f;

        if (std::abs(errorX) > deadzone) {
            m_currentPan -= (errorX * kpPan);
        }
        if (std::abs(errorY) > deadzone) {
            m_currentTilt += (errorY * kpTilt);
        }

        // Constrain servo angles to physical hardware limits (0 to 180 degrees)
        m_currentPan = std::clamp(m_currentPan, 0.0f, 180.0f);
        m_currentTilt = std::clamp(m_currentTilt, 0.0f, 180.0f);

        emit moveServos(static_cast<int>(m_currentPan), static_cast<int>(m_currentTilt));

    } else {
        // TARGET LOST OR OCCLUDED
        m_missedFrames++; // Increment strike counter

        if (m_missedFrames < MAX_MISSED_FRAMES) {
            // PATIENCE ACTIVE: Target lost briefly. Maintain last known position.
            emit targetUpdated(m_lastX, m_lastY, m_lastRadius, frameWidth, frameHeight, true);
        } else {
            // PATIENCE EXPIRED: Target lost for too long. Hide UI reticle.
            emit targetUpdated(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false);
        }
    }
}

// ... keep existing attachSink and frameToMat implementations ...
void BallTracker::attachSink(QVideoSink *sink)
{
    if (!sink)
        return;

    connect(sink, &QVideoSink::videoFrameChanged,
            this, &BallTracker::onVideoFrameChanged);
}

cv::Mat BallTracker::frameToMat(QVideoFrame frame)
{
    if (!frame.map(QVideoFrame::ReadOnly)) {
        qWarning() << "Failed to map QVideoFrame";
        return cv::Mat();
    }

    const int width  = frame.width();
    const int height = frame.height();
    cv::Mat bgr;

    switch (frame.pixelFormat()) {
    case QVideoFrameFormat::Format_NV12: {
        // NV12: one Y plane (plane 0) + interleaved UV plane (plane 1)
        cv::Mat yuv(height + height / 2, width, CV_8UC1);
        memcpy(yuv.data, frame.bits(0), frame.bytesPerLine(0) * height);
        memcpy(yuv.data + width * height, frame.bits(1),
               frame.bytesPerLine(1) * (height / 2));
        cv::cvtColor(yuv, bgr, cv::COLOR_YUV2BGR_NV12);
        break;
    }
    case QVideoFrameFormat::Format_YUYV: {
        cv::Mat yuyv(height, width, CV_8UC2, (void *)frame.bits(0), frame.bytesPerLine(0));
        cv::cvtColor(yuyv, bgr, cv::COLOR_YUV2BGR_YUYV);
        break;
    }
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRX8888: {
        cv::Mat bgra(height, width, CV_8UC4, (void *)frame.bits(0), frame.bytesPerLine(0));
        cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
        break;
    }
    case QVideoFrameFormat::Format_RGBA8888:
    case QVideoFrameFormat::Format_RGBX8888: {
        cv::Mat rgba(height, width, CV_8UC4, (void *)frame.bits(0), frame.bytesPerLine(0));
        cv::cvtColor(rgba, bgr, cv::COLOR_RGBA2BGR);
        break;
    }
    default:
        qWarning() << "Unhandled pixel format:" << frame.pixelFormat();
        break;
    }

    frame.unmap();
    return bgr;
}

