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

    // 2. Extract bounding boxes safely & Draw green boxes for all faces
    std::vector<cv::Rect> faces;
    if (!detections.empty()) {
        for (int i = 0; i < detections.rows; i++) {
            int x = static_cast<int>(detections.at<float>(i, 0));
            int y = static_cast<int>(detections.at<float>(i, 1));
            int w = static_cast<int>(detections.at<float>(i, 2));
            int h = static_cast<int>(detections.at<float>(i, 3));
            float score = detections.at<float>(i, 14); // YuNet confidence

            // Accept angled/profile faces by lowering threshold to 0.45
            if (score < 0.55f) continue;

            x = std::clamp(x, 0, frame.cols - 1);
            y = std::clamp(y, 0, frame.rows - 1);
            w = std::clamp(w, 1, frame.cols - x);
            h = std::clamp(h, 1, frame.rows - y);

            cv::Rect faceRect(x, y, w, h);
            faces.push_back(faceRect);

            cv::rectangle(debugFrame, faceRect, cv::Scalar(0, 255, 0), 2);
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
                    // Initialize spatial reference box on lock
                    m_lastTargetBox = faceRect;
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

    // --- OPTIMIZED DRONE TRACKING PIPELINE ---
    if (m_isTargetLocked && !faces.empty()) {

        // 1. Find the face closest to our last known target center (Spatial Proximity)
        int bestCandidateIndex = -1;
        float minDistance = std::numeric_limits<float>::max();

        cv::Point2f lastCenter(m_lastTargetBox.x + m_lastTargetBox.width / 2.0f,
                               m_lastTargetBox.y + m_lastTargetBox.height / 2.0f);

        for (int i = 0; i < faces.size(); ++i) {
            float x = faces[i].x;
            float y = faces[i].y;
            float w = faces[i].width;
            float h = faces[i].height;
            float score = detections.at<float>(i, 14); // YuNet confidence score

            // Match the detection threshold here as well
            if (score < 0.45f) continue;

            cv::Point2f currentCenter(x + w / 2.0f, y + h / 2.0f);
            float distance = cv::norm(currentCenter - lastCenter);

            if (distance < minDistance) {
                minDistance = distance;
                bestCandidateIndex = i;
            }
        }

        // 2. Run the heavy InsightFace Re-ID ONLY on the single best candidate!
        if (bestCandidateIndex != -1) {
            cv::Rect bestMatchBox = faces[bestCandidateIndex];

            // Crop and extract embedding for ONLY this one face using m_embedder
            cv::Mat faceCrop = frame(bestMatchBox).clone();
            std::vector<float> bestMatchEmbedding = m_embedder.extractFeature(faceCrop);

            float bestScore = 0.0f;
            if (!bestMatchEmbedding.empty() && !m_targetEmbedding.empty()) {
                float dot = 0.0f, normA = 0.0f, normB = 0.0f;
                for (size_t i = 0; i < m_targetEmbedding.size(); ++i) {
                    dot += m_targetEmbedding[i] * bestMatchEmbedding[i];
                    normA += m_targetEmbedding[i] * m_targetEmbedding[i];
                    normB += bestMatchEmbedding[i] * bestMatchEmbedding[i];
                }
                if (normA > 0 && normB > 0) {
                    bestScore = dot / (std::sqrt(normA) * std::sqrt(normB));
                }
            }

            // 3. Two-Tier Confidence & EMA Memory Update (Optimized Thresholds & Logging)
            if (bestScore > 0.40f) {
                bool memoryUpdated = false;

                if (bestScore > 0.55f) { // Memory update threshold (High confidence = Learning)
                    float alpha = 0.10f;
                    for (size_t i = 0; i < m_targetEmbedding.size(); ++i) {
                        m_targetEmbedding[i] = (1.0f - alpha) * m_targetEmbedding[i] + alpha * bestMatchEmbedding[i];
                    }
                    // Re-normalize vector
                    float sum = 0.0f;
                    for (float v : m_targetEmbedding) sum += v * v;
                    float norm = std::sqrt(sum);
                    if (norm > 0) {
                        for (float &v : m_targetEmbedding) v /= norm;
                    }

                    memoryUpdated = true;
                    qDebug() << "[EMA Memory] Updated with new frame angle! Similarity Score:" << bestScore;
                }

                // Save box for next frame's spatial reference
                m_lastTargetBox = bestMatchBox;

                // Draw UI Box (Cyan for Locked Target)
                cv::rectangle(debugFrame, bestMatchBox, cv::Scalar(255, 255, 0), 3);

                QString label;
                if (memoryUpdated) {
                    label = QString("TARGET [LEARNING EMA]: %1").arg(bestScore, 0, 'f', 2);
                } else {
                    label = QString("TARGET [TRACKING]: %1").arg(bestScore, 0, 'f', 2);
                }

                cv::putText(debugFrame, label.toStdString(), cv::Point(bestMatchBox.x, bestMatchBox.y - 10),
                            cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 0), 2);

                targetCenterX = static_cast<float>(bestMatchBox.x + bestMatchBox.width / 2.0f);
                targetCenterY = static_cast<float>(bestMatchBox.y + bestMatchBox.height / 2.0f);
            } else {
                // If score drops below 0.30, consider target lost
                qDebug() << "[Drone Tracker] Target lost, score too low:" << bestScore;
            }
        }
    }

    // 5. Emit the frame to the UI, and the coordinates to the P-Controller
    emit frameProcessed(debugFrame, targetCenterX, targetCenterY, targetRadius,
                        static_cast<float>(frame.cols), static_cast<float>(frame.rows));
}