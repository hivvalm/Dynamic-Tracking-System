#pragma once
#include <QObject>
#include <opencv2/opencv.hpp>
#include "balldetector.h"

class BallDetectorWorker : public QObject
{
    Q_OBJECT
public:
    explicit BallDetectorWorker(QObject *parent = nullptr);

public slots:
    // Receives the frame from the main thread
    void processFrame(const cv::Mat &frame);

signals:
    void detectionDone(float x, float y, float radius, float frameWidth, float frameHeight);
    void frameProcessed(cv::Mat frame, float x, float y, float radius, float frameWidth, float frameHeight);
private:
    BallDetector m_detector;
};