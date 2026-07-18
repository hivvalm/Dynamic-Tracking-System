#include "balldetector.h"

#include <QDebug>

BallDetector::BallDetector()
    : m_env(ORT_LOGGING_LEVEL_WARNING, "DTS-1")
{
}

bool BallDetector::loadModel(const QString &modelPath)
{
    Ort::SessionOptions options;
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

    // Enable CUDA if available
    try {
        OrtCUDAProviderOptions cudaOptions{};
        cudaOptions.device_id = 0;
        options.AppendExecutionProvider_CUDA(cudaOptions);
        qDebug() << "[AI Gimbal] CUDA Execution Provider enabled.";
    } catch (const Ort::Exception &e) {
        qDebug() << "[AI Gimbal] CUDA unavailable, falling back to CPU:" << e.what();
    }

#ifdef _WIN32
    std::basic_string<ORTCHAR_T> ortPath = modelPath.toStdWString();
#else
    std::basic_string<ORTCHAR_T> ortPath = modelPath.toStdString();
#endif

    try
    {
        m_session = std::make_unique<Ort::Session>(
            m_env,
            ortPath.c_str(),
            options);

        qDebug() << "[AI Gimbal] YOLO Model loaded successfully from:" << modelPath;
        return true;
    }
    catch (const Ort::Exception &e)
    {
        qDebug() << "[AI Gimbal] FATAL ERROR - Failed to load model:" << e.what();
        return false;
    }
}
bool BallDetector::detectBall(const cv::Mat &frame, cv::Point &center, float &radius)
{
    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);

    cv::Mat mask;
    cv::Scalar lower_bounds(28, 100, 130);
    cv::Scalar upper_bounds(50, 255, 255);

    cv::inRange(hsv, lower_bounds, upper_bounds, mask);
    // ELLIPSE kernel instead of Mat::ones- it performs better for balls/round objects
    cv::Mat kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7));

    // 1. OPENING: Removes background noise (shrinks the ball slightly)
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel, cv::Point(-1, -1), 2);

    // 2. CLOSING: Fills holes
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, kernel, cv::Point(-1, -1), 2);

    // 3. NEW: Expand the remaining bright core back out to the true size of the ball
    cv::dilate(mask, mask, kernel, cv::Point(-1, -1), 3); // Increase '3' to make the red circle larger
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) {
        return false;
    }

    double maxArea = 0;
    int maxIndex = -1;

    for (int i = 0; i < contours.size(); i++) {
        double area = cv::contourArea(contours[i]);
        if (area > maxArea) {
            maxArea = area;
            maxIndex = i;
        }
    }

    double frameArea = frame.cols * frame.rows;


    if (maxIndex == -1 || maxArea < 200 || maxArea > (frameArea * 0.30)) {
        return false;
    }

    cv::Point2f centerF;
    float radiusF;
    cv::minEnclosingCircle(contours[maxIndex], centerF, radiusF);

    center = cv::Point((int)centerF.x, (int)centerF.y);
    radius = radiusF;

    return true;
}
cv::Mat BallDetector::letterbox(const cv::Mat &src, float &scale, int &padX, int &padY)
{
    int srcW = src.cols, srcH = src.rows;
    scale = std::min((float)INPUT_SIZE / srcW, (float)INPUT_SIZE / srcH);

    int newW = (int)(srcW * scale);
    int newH = (int)(srcH * scale);

    cv::Mat resized;
    cv::resize(src, resized, cv::Size(newW, newH));

    padX = (INPUT_SIZE - newW) / 2;
    padY = (INPUT_SIZE - newH) / 2;

    cv::Mat out(INPUT_SIZE, INPUT_SIZE, src.type(), cv::Scalar(114, 114, 114));
    resized.copyTo(out(cv::Rect(padX, padY, newW, newH)));

    return out;
}

cv::Mat BallDetector::runInference(const cv::Mat &frame, float &scale, int &padX, int &padY)
{
    if (!m_session) {
        qDebug() << "runInference called before loadModel";
        return cv::Mat();
    }

    // 1. Letterbox resize to 640x640
    cv::Mat letter = letterbox(frame, scale, padX, padY);

    // 2. BGR -> RGB, uint8 -> float32 [0,1]
    cv::Mat rgb;
    cv::cvtColor(letter, rgb, cv::COLOR_BGR2RGB);
    rgb.convertTo(rgb, CV_32F, 1.0 / 255.0);

    // 3. HWC -> CHW
    std::vector<cv::Mat> channels(3);
    cv::split(rgb, channels);

    std::vector<float> inputData(3 * INPUT_SIZE * INPUT_SIZE);
    size_t planeSize = INPUT_SIZE * INPUT_SIZE;
    for (int c = 0; c < 3; c++)
        memcpy(inputData.data() + c * planeSize, channels[c].data, planeSize * sizeof(float));

    // 4. Build input tensor
    std::array<int64_t, 4> inputShape{1, 3, INPUT_SIZE, INPUT_SIZE};

    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);

    Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
        memInfo, inputData.data(), inputData.size(),
        inputShape.data(), inputShape.size());

    // 5. Run
    const char *inputNames[]  = {"images"};
    const char *outputNames[] = {"output0"};

    auto outputTensors = m_session->Run(
        Ort::RunOptions{nullptr},
        inputNames, &inputTensor, 1,
        outputNames, 1);

    // 6. Wrap raw output as cv::Mat (84 x 8400), squeezing batch dim
    float *outData = outputTensors[0].GetTensorMutableData<float>();
    auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();
    // shape is {1, 84, 8400}

    cv::Mat output((int)shape[1], (int)shape[2], CV_32F, outData);
    return output.clone();  // clone: outputTensors goes out of scope after return
}
bool BallDetector::decodeDetections(const cv::Mat &output,
                                    float scale, int padX, int padY,
                                    int origWidth, int origHeight,
                                    cv::Point &center, float &radius,
                                    float confThreshold)
{
    // output is 84 rows x 8400 cols
    // row 0-3: cx, cy, w, h (in 640x640 letterboxed space)
    // row 4+classIdx: class confidence, sports ball = class 32

    const int sportsBallRow = 4 + 32;
    const int numCandidates = output.cols;

    float bestScore = 0.0f;
    int bestIdx = -1;

    for (int i = 0; i < numCandidates; i++) {
        float score = output.at<float>(sportsBallRow, i);
        if (score > bestScore) {
            bestScore = score;
            bestIdx = i;
        }
    }

    if (bestIdx == -1 || bestScore < confThreshold) {
        return false;
    }

    float cx = output.at<float>(0, bestIdx);
    float cy = output.at<float>(1, bestIdx);
    float w  = output.at<float>(2, bestIdx);
    float h  = output.at<float>(3, bestIdx);

    // Undo letterbox: remove padding, undo scale
    cx = (cx - padX) / scale;
    cy = (cy - padY) / scale;
    w  = w / scale;
    h  = h / scale;

    // Clamp to frame bounds just in case
    cx = std::clamp(cx, 0.0f, (float)origWidth);
    cy = std::clamp(cy, 0.0f, (float)origHeight);

    center = cv::Point((int)cx, (int)cy);
    radius = std::max(w, h) / 2.0f;

    return true;
}
