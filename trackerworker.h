#pragma once
#include <QObject>
#include <opencv2/opencv.hpp>
#include <opencv2/objdetect.hpp> // For YuNet Face Detection
#include <atomic>
#include "faceembedder.h"
#include <QDebug>

class TrackerWorker : public QObject
{
    Q_OBJECT
public:
    explicit TrackerWorker(QObject *parent = nullptr);

public slots:
    // Receives the frame from the main thread
    void processFrame(const cv::Mat &frame);

    void onTargetSelected(float normX, float normY) {
        // 3. Check if the cross-thread signal reached the worker
        qDebug() << "[C++ Worker] Signal received in background thread!";
        m_clickNormX = normX;
        m_clickNormY = normY;
        m_pendingTargetSelection.store(true);
    }

signals:
    void detectionDone(float x, float y, float radius, float frameWidth, float frameHeight);
    void frameProcessed(cv::Mat frame, float x, float y, float radius, float frameWidth, float frameHeight);

private:
    FaceEmbedder m_embedder;

    // OpenCV's native Face Engine
    cv::Ptr<cv::FaceDetectorYN> m_faceDetector;

    std::atomic<bool> m_pendingTargetSelection{false};
    float m_clickNormX = 0.0f;
    float m_clickNormY = 0.0f;

    cv::Rect m_lastTargetBox;

    // --- Re-ID Memory ---
    std::vector<float> m_targetEmbedding;
    bool m_isTargetLocked = false;
};