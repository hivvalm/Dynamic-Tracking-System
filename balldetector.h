#pragma once

#include <opencv2/opencv.hpp>
#include <onnxruntime_cxx_api.h>
#include <memory>
#include <QString>

class BallDetector
{
public:
    BallDetector();

    bool loadModel(const QString &modelPath);

    bool detectBall(const cv::Mat& frame,
                    cv::Point& center,
                    float& radius);

    // NEW: run YOLO inference, return raw output tensor as cv::Mat
    // shaped 84 x 8400 (squeeze off the batch dim of 1).
    // Also fills scale/padX/padY so chunk 2 can map boxes back
    // to original frame coordinates.
    cv::Mat runInference(const cv::Mat &frame,
                         float &scale, int &padX, int &padY);
    // NEW: decode raw 84x8400 output into a ball center + radius,
    // in original frame coordinates. Returns false if nothing found.
    bool decodeDetections(const cv::Mat &output,
                          float scale, int padX, int padY,
                          int origWidth, int origHeight,
                          cv::Point &center, float &radius,
                          float confThreshold = 0.35f);
    cv::Mat letterbox(const cv::Mat &src, float &scale, int &padX, int &padY);


private:
    Ort::Env m_env;
    std::unique_ptr<Ort::Session> m_session;

    static constexpr int INPUT_SIZE = 640;

};