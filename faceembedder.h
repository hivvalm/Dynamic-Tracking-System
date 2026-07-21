#pragma once
#include <opencv2/opencv.hpp>
#include <onnxruntime_cxx_api.h>
#include <vector>
#include <QString>
#include <memory>

class FaceEmbedder
{
public:
    FaceEmbedder();

    // Loads w600k_mbf.onnx
    bool loadModel(const QString &modelPath);

    // Takes a cropped face, returns a 512-dimensional fingerprint
    std::vector<float> extractFeature(const cv::Mat &faceCrop);

    // Compares two fingerprints. Returns 0.0 to 1.0.
    static float cosineSimilarity(const std::vector<float> &v1, const std::vector<float> &v2);

private:
    Ort::Env m_env;
    std::unique_ptr<Ort::Session> m_session;

    // MobileFaceNet standard input
    static constexpr int INPUT_SIZE = 112;

    // Internal helper for Best Practice #2
    cv::Mat preprocess(const cv::Mat &faceCrop);
};