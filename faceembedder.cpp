#include "faceembedder.h"
#include <QDebug>
#include <cmath>

FaceEmbedder::FaceEmbedder()
    : m_env(ORT_LOGGING_LEVEL_WARNING, "FaceEmbedder")
{
}

bool FaceEmbedder::loadModel(const QString &modelPath)
{
    Ort::SessionOptions options;
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

    // Enable CUDA specifically for the embedder as well
    try {
        OrtCUDAProviderOptions cudaOptions{};
        cudaOptions.device_id = 0;
        options.AppendExecutionProvider_CUDA(cudaOptions);
    } catch (...) {
        qDebug() << "[FaceEmbedder] CUDA unavailable, falling back to CPU.";
    }

#ifdef _WIN32
    std::basic_string<ORTCHAR_T> ortPath = modelPath.toStdWString();
#else
    std::basic_string<ORTCHAR_T> ortPath = modelPath.toStdString();
#endif

    try {
        m_session = std::make_unique<Ort::Session>(m_env, ortPath.c_str(), options);
        qDebug() << "[FaceEmbedder] Model loaded successfully from:" << modelPath;
        return true;
    } catch (const Ort::Exception &e) {
        qDebug() << "[FaceEmbedder] FATAL ERROR - Failed to load model:" << e.what();
        return false;
    }
}

cv::Mat FaceEmbedder::preprocess(const cv::Mat &faceCrop)
{
    cv::Mat resized, rgb, floatMat;

    // 1. Standardize aspect ratio to 112x112
    cv::resize(faceCrop, resized, cv::Size(INPUT_SIZE, INPUT_SIZE));

    // 2. BGR to RGB (ONNX expects RGB)
    cv::cvtColor(resized, rgb, cv::COLOR_BGR2RGB);

    // 3. Convert integer pixels to float32
    rgb.convertTo(floatMat, CV_32F);

    // 4. InsightFace Normalization formula: (Pixel - 127.5) / 127.5
    floatMat = (floatMat - 127.5f) / 127.5f;

    return floatMat;
}

std::vector<float> FaceEmbedder::extractFeature(const cv::Mat &faceCrop)
{
    if (!m_session || faceCrop.empty()) return {};

    cv::Mat preprocessed = preprocess(faceCrop);

    // Convert from HWC (Height, Width, Channel) to CHW format
    std::vector<cv::Mat> channels(3);
    cv::split(preprocessed, channels);

    std::vector<float> inputData(3 * INPUT_SIZE * INPUT_SIZE);
    size_t planeSize = INPUT_SIZE * INPUT_SIZE;
    for (int c = 0; c < 3; c++) {
        memcpy(inputData.data() + c * planeSize, channels[c].data, planeSize * sizeof(float));
    }

    std::array<int64_t, 4> inputShape{1, 3, INPUT_SIZE, INPUT_SIZE};

    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
        memInfo, inputData.data(), inputData.size(), inputShape.data(), inputShape.size());

    // Dynamically retrieve the input/output names from the specific ONNX graph
    Ort::AllocatorWithDefaultOptions allocator;
    auto inputNamePtr = m_session->GetInputNameAllocated(0, allocator);
    auto outputNamePtr = m_session->GetOutputNameAllocated(0, allocator);

    const char* inputNames[] = { inputNamePtr.get() };
    const char* outputNames[] = { outputNamePtr.get() };

    try {
        auto outputTensors = m_session->Run(
            Ort::RunOptions{nullptr}, inputNames, &inputTensor, 1, outputNames, 1);

        float *outData = outputTensors[0].GetTensorMutableData<float>();
        auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();

        // Insightface MobileFaceNet outputs a 512-dim vector
        int embeddingSize = static_cast<int>(shape[1]);

        std::vector<float> embedding(outData, outData + embeddingSize);

        // Apply L2 Normalization (Critical for Cosine Similarity to work accurately)
        float sum = 0.0f;
        for (float v : embedding) sum += v * v;
        float norm = std::sqrt(sum);
        if (norm > 0) {
            for (float &v : embedding) v /= norm;
        }

        return embedding;
    } catch (const Ort::Exception &e) {
        qDebug() << "ONNX Inference Error:" << e.what();
        return {};
    }
}

float FaceEmbedder::cosineSimilarity(const std::vector<float> &v1, const std::vector<float> &v2)
{
    if (v1.empty() || v2.empty() || v1.size() != v2.size()) return 0.0f;

    float dotProduct = 0.0f;
    float norm1 = 0.0f;
    float norm2 = 0.0f;

    for (size_t i = 0; i < v1.size(); i++) {
        dotProduct += v1[i] * v2[i];
        norm1 += v1[i] * v1[i];
        norm2 += v2[i] * v2[i];
    }

    if (norm1 == 0.0f || norm2 == 0.0f) return 0.0f;
    return dotProduct / (std::sqrt(norm1) * std::sqrt(norm2));
}