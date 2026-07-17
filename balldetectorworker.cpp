#include "balldetectorworker.h"
#include <QCoreApplication>
#include <QDebug>

BallDetectorWorker::BallDetectorWorker(QObject *parent) : QObject(parent)
{
    // Load the ONNX model using a portable, relative path
    QString modelPath = QCoreApplication::applicationDirPath() + "/models/yolo11n.onnx";
    m_detector.loadModel(modelPath);
}

void BallDetectorWorker::processFrame(const cv::Mat &frame)
{
    if (frame.empty()) {
        emit detectionDone(-1.0f, -1.0f, -1.0f, 0.0f, 0.0f);
        return;
    }

    float scale;
    int padX, padY;

    // 1. Primary Tracker: Run YOLO Inference
    cv::Mat letterboxFrame = m_detector.letterbox(frame, scale, padX, padY);
    cv::Mat output = m_detector.runInference(frame, scale, padX, padY);

    cv::Point center;
    float radius;

    // Decode YOLO detections (Confidence threshold set to 0.08f)
    bool yoloFound = m_detector.decodeDetections(output, scale, padX, padY, frame.cols, frame.rows, center, radius, 0.08f);

    // 2. Hybrid Cascade Tracker Logic
    if (yoloFound) {
        // SUCCESS: YOLO successfully detected the target
        emit detectionDone(static_cast<float>(center.x), static_cast<float>(center.y), radius,
                           static_cast<float>(frame.cols), static_cast<float>(frame.rows));
    } else {
        // FALLBACK: YOLO failed (likely due to motion blur). Hand over to HSV color tracking.
        bool hsvFound = m_detector.detectBall(frame, center, radius);

        if (hsvFound) {
            // SUCCESS: HSV safely tracked the green/yellow color blob
            emit detectionDone(static_cast<float>(center.x), static_cast<float>(center.y), radius,
                               static_cast<float>(frame.cols), static_cast<float>(frame.rows));
        } else {
            // TOTAL FAILURE: Target is completely lost or out of frame
            emit detectionDone(-1.0f, -1.0f, -1.0f, 0.0f, 0.0f);
        }
    }
}