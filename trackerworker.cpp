#include "TrackerWorker.h"
#include <QCoreApplication>
#include <QDebug>
#include <algorithm> // Required for std::clamp and std::max

TrackerWorker::TrackerWorker(QObject *parent) : QObject(parent)
{
    // 1. Load the InsightFace Embedder (Generates the 512D fingerprint)
    QString faceModelPath = QCoreApplication::applicationDirPath() + "/models/w600k_mbf.onnx";
    m_embedder.loadModel(faceModelPath);

    // 2. Load OpenCV's built-in YuNet Face Detector (Handles bounding boxes natively)
    QString yuNetPath = QCoreApplication::applicationDirPath() + "/models/face_detection_yunet_2023mar.onnx";
    m_faceDetector = cv::FaceDetectorYN::create(
        yuNetPath.toStdString(), "", cv::Size(640, 640), 0.50f, 0.30f, 5000);
}

void TrackerWorker::processFrame(const cv::Mat &frame)
{
    if (frame.empty()) return;
    cv::Mat debugFrame = frame.clone();

    // 1. Run YuNet
    m_faceDetector->setInputSize(cv::Size(frame.cols, frame.rows));
    cv::Mat detections;
    m_faceDetector->detect(frame, detections);

    // 2. Extract bounding boxes safely
    std::vector<cv::Rect> faces;
    if (!detections.empty()) {
        for (int i = 0; i < detections.rows; i++) {
            int x = static_cast<int>(detections.at<float>(i, 0));
            int y = static_cast<int>(detections.at<float>(i, 1));
            int w = static_cast<int>(detections.at<float>(i, 2));
            int h = static_cast<int>(detections.at<float>(i, 3));

            // Clamp strictly to frame bounds to prevent segmentation faults during cropping
            x = std::clamp(x, 0, frame.cols - 1);
            y = std::clamp(y, 0, frame.rows - 1);
            w = std::clamp(w, 1, frame.cols - x);
            h = std::clamp(h, 1, frame.rows - y);

            faces.push_back(cv::Rect(x, y, w, h));
        }
    }

    // 3. TARGET INITIALIZATION (When user clicks the QML UI)
    if (m_pendingTargetSelection.load()) {
        int clickX = static_cast<int>(m_clickNormX * frame.cols);
        int clickY = static_cast<int>(m_clickNormY * frame.rows);
        cv::Point clickPoint(clickX, clickY);

        for (const auto& faceRect : faces) {
            if (faceRect.contains(clickPoint)) {

                // Extract the face and generate the mathematical fingerprint!
                cv::Mat croppedTarget = frame(faceRect).clone();
                m_targetEmbedding = m_embedder.extractFeature(croppedTarget);

                if (!m_targetEmbedding.empty()) {
                    qDebug() << "[Re-ID] Target Locked! Extracted 512D vector.";
                    m_isTargetLocked = true;
                }
                break;
            }
        }
        m_pendingTargetSelection.store(false);
    }

    // 4. CONTINUOUS TRACKING & ARDUINO CONTROL
    float targetCenterX = -1.0f;
    float targetCenterY = -1.0f;
    float targetRadius = -1.0f;

    if (m_isTargetLocked && !m_targetEmbedding.empty()) {

        float bestScore = 0.0f;
        cv::Rect bestMatchBox;
        std::vector<float> bestMatchEmbedding; // Declared outside the loop to persist for EMA update

        // Check every face in the frame against our saved memory
        for (const auto& faceRect : faces) {
            cv::Mat currentFace = frame(faceRect).clone();
            std::vector<float> currentEmbedding = m_embedder.extractFeature(currentFace);

            float similarity = FaceEmbedder::cosineSimilarity(m_targetEmbedding, currentEmbedding);

            if (similarity > bestScore) {
                bestScore = similarity;
                bestMatchBox = faceRect;
                bestMatchEmbedding = currentEmbedding; // Save the winning vector for memory updating
            }
        }

        // Print the score on every frame so you can watch it change as you turn your head
        qDebug() << "[Re-ID] Similarity Score:" << bestScore;

        // 1. STRICTER TRACKING THRESHOLD (0.40 instead of 0.20)
        // Prevents jumping to a different person when the target leaves
        if (bestScore > 0.40f && !bestMatchEmbedding.empty()) {

            // 2. PROTECTED DYNAMIC MEMORY (EMA)
            // ONLY update memory if we are highly confident it's the same person (> 0.60)
            // This prevents "Memory Poisoning" from accidental ID switches
            if (bestScore > 0.60f) {
                float alpha = 0.10f;
                for (size_t i = 0; i < m_targetEmbedding.size(); ++i) {
                    m_targetEmbedding[i] = (1.0f - alpha) * m_targetEmbedding[i] + alpha * bestMatchEmbedding[i];
                }

                // Re-normalize the vector after blending
                float sum = 0.0f;
                for (float v : m_targetEmbedding) sum += v * v;
                float norm = std::sqrt(sum);
                if (norm > 0) {
                    for (float &v : m_targetEmbedding) v /= norm;
                }
            }

            // Draw Cyan box for the locked target
            cv::rectangle(debugFrame, bestMatchBox, cv::Scalar(255, 255, 0), 3);

            // Put the similarity score on the screen
            QString label = QString("LOCKED: %1").arg(bestScore, 0, 'f', 2);
            cv::putText(debugFrame, label.toStdString(), cv::Point(bestMatchBox.x, bestMatchBox.y - 10),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 0), 2);

            // Calculate center point to send to Arduino Pan/Tilt servos
            targetCenterX = static_cast<float>(bestMatchBox.x + bestMatchBox.width / 2.0f);
            targetCenterY = static_cast<float>(bestMatchBox.y + bestMatchBox.height / 2.0f);
            targetRadius = static_cast<float>(std::max(bestMatchBox.width, bestMatchBox.height) / 2.0f);

        } else {
            qDebug() << "[Re-ID] Target lost or occluded.";
        }
        // Draw generic green boxes for all OTHER people in the frame
        for (const auto& faceRect : faces) {
            if (faceRect != bestMatchBox) {
                cv::rectangle(debugFrame, faceRect, cv::Scalar(0, 255, 0), 1);
            }
        }

    } else {
        // Just draw generic green boxes if no target is locked yet
        for (const auto& faceRect : faces) {
            cv::rectangle(debugFrame, faceRect, cv::Scalar(0, 255, 0), 2);
        }
    }

    // 5. Emit the frame to the UI, and the coordinates to the P-Controller
    emit frameProcessed(debugFrame, targetCenterX, targetCenterY, targetRadius,
                        static_cast<float>(frame.cols), static_cast<float>(frame.rows));
}