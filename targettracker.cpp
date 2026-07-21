#include "targettracker.h"
#include "trackerworker.h"
#include <QDebug>
#include <algorithm>

TargetTracker::TargetTracker(QObject *parent) : QObject(parent)
{
    // CRITICAL: Teach Qt how to pass cv::Mat between threads safely
    qRegisterMetaType<cv::Mat>("cv::Mat");

    // 1. Create worker WITHOUT a parent
    m_worker = new TrackerWorker();

    // 2. Move worker to background thread
    m_worker->moveToThread(&m_inferenceThread);

    // 3. Connect cross-thread signals and slots
    connect(this, &TargetTracker::requestInference,
            m_worker, &TrackerWorker::processFrame);

    connect(this, &TargetTracker::targetSelected,
            m_worker, &TrackerWorker::onTargetSelected);

    connect(m_worker, &TrackerWorker::frameProcessed,
            this, &TargetTracker::onFrameProcessed);

    // 4. Ensure worker is deleted when thread stops
    connect(&m_inferenceThread, &QThread::finished,
            m_worker, &QObject::deleteLater);

    // 5. Start the background loop
    m_inferenceThread.start();
}

TargetTracker::~TargetTracker()
{
    // Safely shut down the background thread
    m_inferenceThread.quit();
    m_inferenceThread.wait();
}

void TargetTracker::onVideoFrameChanged(const QVideoFrame &frame)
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

void TargetTracker::onFrameProcessed(cv::Mat processedFrame, float x, float y, float radius, float frameWidth, float frameHeight)
{
    // 1. Evaluate the detection for the servos
    if (x >= 0.0f && y >= 0.0f) {
        m_missedFrames = 0;

        float frameCenterX = frameWidth / 2.0f;
        float frameCenterY = frameHeight / 2.0f;
        float errorX = x - frameCenterX;
        float errorY = y - frameCenterY;

        float kpPan = 0.008f;
        float kpTilt = 0.008f;
        float deadzone = 40.0f;

        if (std::abs(errorX) > deadzone) {
            m_currentPan -= (errorX * kpPan);
        }
        if (std::abs(errorY) > deadzone) {
            m_currentTilt += (errorY * kpTilt);
        }

        m_currentPan = std::clamp(m_currentPan, 0.0f, 180.0f);
        m_currentTilt = std::clamp(m_currentTilt, 0.0f, 180.0f);

        emit moveServos(static_cast<int>(m_currentPan), static_cast<int>(m_currentTilt));
    } else {
        m_missedFrames++;
    }

    // 2. Convert and push the drawn OpenCV frame directly to QML
    if (m_displaySink && !processedFrame.empty()) {
        cv::Mat rgba;
        cv::cvtColor(processedFrame, rgba, cv::COLOR_BGR2RGBA);

        QImage img((const unsigned char*)rgba.data, rgba.cols, rgba.rows, rgba.step, QImage::Format_RGBA8888);

        QVideoFrameFormat format(img.size(), QVideoFrameFormat::Format_RGBA8888);
        QVideoFrame outFrame(format);

        if (outFrame.map(QVideoFrame::WriteOnly)) {
            memcpy(outFrame.bits(0), img.constBits(), img.sizeInBytes());
            outFrame.unmap();

            m_displaySink->setVideoFrame(outFrame);
        }
    }

    // 3. Unlock the gate so the camera can send the next frame
    m_isProcessing.store(false);
}

void TargetTracker::setDisplaySink(QVideoSink *sink)
{
    m_displaySink = sink;
}

void TargetTracker::attachSink(QVideoSink *sink)
{
    if (!sink)
        return;

    connect(sink, &QVideoSink::videoFrameChanged,
            this, &TargetTracker::onVideoFrameChanged);
}

cv::Mat TargetTracker::frameToMat(QVideoFrame frame)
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