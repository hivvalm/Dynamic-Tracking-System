#pragma once
#include <QObject>
#include <QVideoSink>
#include <QVideoFrame>
#include <QThread>
#include <atomic>
#include <opencv2/opencv.hpp>

class BallDetectorWorker; // Forward declaration

class BallTracker : public QObject
{
    Q_OBJECT

public:
    explicit BallTracker(QObject *parent = nullptr);
    ~BallTracker();
    Q_INVOKABLE void setDisplaySink(QVideoSink *sink);
    Q_INVOKABLE void attachSink(QVideoSink *sink);

signals:
    void requestInference(const cv::Mat &frame);
    void targetUpdated(float x, float y, float radius, float frameWidth, float frameHeight, bool isVisible);
    void moveServos(int panAngle, int tiltAngle);

private slots:
    void onVideoFrameChanged(const QVideoFrame &frame);
    void onFrameProcessed(cv::Mat processedFrame, float x, float y, float radius, float frameWidth, float frameHeight);

private:
    QVideoSink *m_videoSink = nullptr;

    QVideoSink *m_displaySink = nullptr;

    QThread m_inferenceThread;
    BallDetectorWorker *m_worker = nullptr;
    std::atomic<bool> m_isProcessing{false};

    cv::Mat frameToMat(QVideoFrame frame);

    // --- TEMPORAL MEMORY VARIABLES ---
    float m_lastX = 0.0f;
    float m_lastY = 0.0f;
    float m_lastRadius = 0.0f;
    int m_missedFrames = 0;

    // How many frames to wait before giving up (10 frames is roughly 1/3 of a second)
    const int MAX_MISSED_FRAMES = 10;

    // Start servos exactly in the middle at 90 degrees
    float m_currentPan = 90.0f;
    float m_currentTilt = 90.0f;
};
