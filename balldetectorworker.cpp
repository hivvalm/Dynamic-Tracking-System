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

    // 1. Create a mutable copy for debug drawing
    cv::Mat debugFrame = frame.clone();

    float scale;
    int padX, padY;

    cv::Mat letterboxFrame = m_detector.letterbox(frame, scale, padX, padY);
    cv::Mat output = m_detector.runInference(frame, scale, padX, padY);

    cv::Point center;
    float radius;

    bool yoloFound = m_detector.decodeDetections(output, scale, padX, padY, frame.cols, frame.rows, center, radius, 0.20f);

    if (yoloFound) {
        // Draw GREEN circle for YOLO
        cv::circle(debugFrame, center, radius, cv::Scalar(0, 255, 0), 2);
        emit frameProcessed(debugFrame, static_cast<float>(center.x), static_cast<float>(center.y), radius, static_cast<float>(frame.cols), static_cast<float>(frame.rows));
    } else {
        bool hsvFound = m_detector.detectBall(frame, center, radius);
        if (hsvFound) {
            // Draw RED circle for HSV
            cv::circle(debugFrame, center, radius, cv::Scalar(0, 0, 255), 2);
            emit frameProcessed(debugFrame, static_cast<float>(center.x), static_cast<float>(center.y), radius, static_cast<float>(frame.cols), static_cast<float>(frame.rows));
        } else {
            // TOTAL FAILURE
            emit frameProcessed(debugFrame, -1.0f, -1.0f, -1.0f, 0.0f, 0.0f);
        }
    }


}