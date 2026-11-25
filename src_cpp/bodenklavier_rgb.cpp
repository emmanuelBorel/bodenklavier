#include <opencv2/opencv.hpp>

#include <opencv2/aruco.hpp>

#include <iostream>

#include <vector>

#include <string>

#include <array>

#include <cmath>

#include <algorithm>

#include "PianoLayout.h"

#include "ConflictResolver.h"

#include "KeyStateManager.h"

#include <SDL2/SDL.h>

#include <SDL2/SDL_mixer.h>

#include <map>

#include <memory>

#include <cstdint>
#include <chrono>
#include <iomanip>
#include <sstream>

// Gemeinsame Audio-Engine mit dem Astra-Depth-Programm.
#include "AudioEngine.h"

#include "NoteMapper.h"

int main() {

const std::string calibrationDir = "config/calibration/";

    cv::FileStorage fs(calibrationDir + "rgb_reference.yml", cv::FileStorage::READ);

    if (!fs.isOpened()) {

        std::cerr << "rgb_reference.yml konnte nicht gelesen werden\n";

        return 1;

    }

int imageWidth = 0, imageHeight = 0, rectWidth = 0, rectHeight = 0;

    std::vector<cv::Point2f> matCorners;

    fs["image_width"] >> imageWidth;

    fs["image_height"] >> imageHeight;

    fs["rectified_width"] >> rectWidth;

    fs["rectified_height"] >> rectHeight;

    fs["corners"] >> matCorners;

    fs.release();

    if (matCorners.size() != 4 || imageWidth <= 0 || imageHeight <= 0 ||

        rectWidth <= 0 || rectHeight <= 0) {

        std::cerr << "Ungültige RGB-Kalibrierung.\n";

        return 1;

    }

const std::vector<cv::Point2f> rectCorners = {

        {0.f, 0.f}, {float(rectWidth - 1), 0.f},

        {float(rectWidth - 1), float(rectHeight - 1)},

        {0.f, float(rectHeight - 1)}

    };

    cv::Mat homography = cv::getPerspectiveTransform(matCorners, rectCorners);

    cv::FileStorage arucoFile(calibrationDir + "rgb_aruco_points.yml", cv::FileStorage::READ);

    if (!arucoFile.isOpened()) {

        std::cerr << "rgb_aruco_points.yml konnte nicht gelesen werden\n";

        return 1;

    }

    std::vector<cv::Point2f> arucoReference;

    arucoFile["aruco_rectified_centers"] >> arucoReference;

    arucoFile.release();

    if (arucoReference.size() != 4) {

        std::cerr << "Ungültige ArUco-Referenz (4 Mittelpunkte erforderlich).\n";

        return 1;

    }

    cv::VideoCapture camera(0, cv::CAP_V4L2);

    if (!camera.isOpened()) {

        std::cerr << "Webcam nicht erreichbar.\n";

        return 1;

    }

    camera.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));

    camera.set(cv::CAP_PROP_FRAME_WIDTH, imageWidth);

    camera.set(cv::CAP_PROP_FRAME_HEIGHT, imageHeight);

    camera.set(cv::CAP_PROP_FPS, 30);

    camera.set(cv::CAP_PROP_BUFFERSIZE, 1); // Minimalen Puffer anfordern (abhängig vom V4L2-Treiber)

auto dictionary = cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);

    cv::aruco::DetectorParameters parameters;

    parameters.adaptiveThreshWinSizeMin = 3;

    parameters.adaptiveThreshWinSizeMax = 53;

    parameters.adaptiveThreshWinSizeStep = 4;

    parameters.minMarkerPerimeterRate = 0.015;

    parameters.cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;

    parameters.errorCorrectionRate = 0.6;

    cv::aruco::ArucoDetector detector(dictionary, parameters);

    PianoLayout pianoLayout(rectWidth, rectHeight);

    cv::Mat frame, referenceRGB, grayReferenceCached, referenceChromaCached;

bool shadowFilterEnabled = true;

const cv::Rect imageBounds(0, 0, rectWidth, rectHeight);

const auto& keys = pianoLayout.getKeys();

    ConflictResolver conflictResolver;

    KeyStateManager stateManager(keys);

    std::vector<bool> active(keys.size(), false);

    AudioEngine audio;

    NoteMapper noteMapper;

const bool audioReady = audio.initialize("media/sounds_piano");

    if (audioReady) {

const std::vector<std::string> notes = {

            "C4", "D4", "E4", "F4", "G4", "A4", "B4",

            "C5", "D5", "E5", "F5", "G5", "A5", "B5",

            "Cs4", "Ds4", "Fs4", "Gs4", "As4",

            "Cs5", "Ds5", "Fs5", "Gs5", "As5"

        };

int loaded = 0;

        // Die 24 Lademeldungen der AudioEngine unterdrücken.
        std::ostringstream suppressedAudioLogs;
        std::streambuf* originalOutput = std::cout.rdbuf(suppressedAudioLogs.rdbuf());
        for (const auto& note : notes)
            if (audio.loadSound(note, note + ".wav")) ++loaded;
        std::cout.rdbuf(originalOutput);

        std::cout << "RGB10.9 : " << loaded << "/24 Audio-Samples geladen.\n";

    } else {

        std::cerr << "Audio nicht verfügbar: Erkennung bleibt aktiv.\n";

    }



    std::vector<int> candidateFrames(keys.size(), 0);

constexpr int kSwitchConfirmationFrames = 2; // RGB10.9: weniger Verzögerung; KeyStateManager behält seine Bestätigung

constexpr int kMinBlobArea = 90;

    std::cout << "RGB10.9 - Polyphonie pro Taste (maximal 2 Noten)\n"

              << "C = leere Matte | H = Schattenfilter AN/AUS | S = ArUco-Bild | Q = Beenden\n";

    while (true) {

        if (!camera.read(frame) || frame.empty()) {

            std::cerr << "Fehler beim Lesen des Videos.\n";

            break;

        }

        // T5: Beginn der Bildverarbeitung (ohne Kameraaufnahme).
        const auto processingStart = std::chrono::steady_clock::now();

        if (frame.cols != imageWidth || frame.rows != imageHeight) {

            std::cerr << "Auflösung ist mit der Kalibrierung nicht kompatibel.\n";

            break;

        }

        std::vector<int> ids;

        std::vector<std::vector<cv::Point2f>> corners;

        detector.detectMarkers(frame, corners, ids);

        std::array<cv::Point2f, 4> detectedCenters{};

        std::array<bool, 4> found{};

        for (size_t i = 0; i < ids.size(); ++i) {

const int id = ids[i];

            if (id < 0 || id > 3 || corners[i].size() != 4) continue;

            cv::Point2f center(0.f, 0.f);

            for (const auto& p : corners[i]) center += p;

            detectedCenters[id] = center * 0.25f;

            found[id] = true;

        }

const bool allFound = found[0] && found[1] && found[2] && found[3];

        if (allFound) {

            std::vector<cv::Point2f> src(detectedCenters.begin(), detectedCenters.end());

            cv::Mat candidate = cv::getPerspectiveTransform(src, arucoReference);

            if (cv::checkRange(candidate) && std::abs(cv::determinant(candidate)) > 1e-12) {

                homography = candidate;

            }

        }

        cv::Mat rectified;

        cv::warpPerspective(frame, rectified, homography,

                            cv::Size(rectWidth, rectHeight));

        cv::Mat cameraView = frame.clone();

        if (!ids.empty()) cv::aruco::drawDetectedMarkers(cameraView, corners, ids);

int requiredCount = 0;

        for (bool present : found) if (present) ++requiredCount;

        cv::putText(cameraView, "ArUco: " + std::to_string(requiredCount) + "/4",

                    {20, 35}, cv::FONT_HERSHEY_SIMPLEX, 0.8,

                    allFound ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 0, 255), 2);

        cv::putText(cameraView,

                    allFound ? "AUTO CALIBRATION: OK" : "AUTO CALIBRATION: LAST VALID",

                    {20, 70}, cv::FONT_HERSHEY_SIMPLEX, 0.55,

                    allFound ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 165, 255), 2);

        cv::imshow("RGB - Webcam", cameraView);

        cv::Mat layoutView = rectified.clone();

        pianoLayout.draw(layoutView);

        cv::imshow("RGB - Tapis rectifie", layoutView);

        if (!referenceRGB.empty()) {

            cv::Mat grayCurrent, grayReference, difference, mask;

            cv::cvtColor(rectified, grayCurrent, cv::COLOR_BGR2GRAY);

            grayReference = grayReferenceCached;

            cv::GaussianBlur(grayCurrent, grayCurrent, {5, 5}, 0);

            cv::absdiff(grayCurrent, grayReference, difference);

            cv::threshold(difference, mask, 30, 255, cv::THRESH_BINARY);

            // RGB10.9: suppress probable cast shadows using chromaticity.
            // A cast shadow mainly changes brightness, not relative B/G/R.
            // Only suppress DARKENED pixels, never brightened ones.
            if (shadowFilterEnabled && !referenceChromaCached.empty()) {

                cv::Mat current32, currentSum, currentChroma;

                rectified.convertTo(current32, CV_32FC3);

                cv::Mat channels[3];

                cv::split(current32, channels);

                currentSum = channels[0] + channels[1] + channels[2] + 3.0f;

                std::vector<cv::Mat> chromaChannels(3);

                for (int c = 0; c < 3; ++c)

                    chromaChannels[c] = channels[c] / currentSum;

                cv::merge(chromaChannels, currentChroma);

                cv::Mat ref32, refChannels[3], curChannels[3];

                cv::split(referenceChromaCached, refChannels);

                cv::split(currentChroma, curChannels);

                cv::Mat chromaDiff = cv::abs(curChannels[0] - refChannels[0])

                                   + cv::abs(curChannels[1] - refChannels[1])

                                   + cv::abs(curChannels[2] - refChannels[2]);

                // RGB10.9: intensity ratio in [0.45, 0.94],
                // chromaticity L1 distance below 0.12 => likely shadow.
                cv::Mat grayRef32, grayCur32, ratio;

                grayReferenceCached.convertTo(grayRef32, CV_32F);

                grayCurrent.convertTo(grayCur32, CV_32F);

                cv::divide(grayCur32 + 3.0f, grayRef32 + 3.0f, ratio);

                cv::Mat shadow = (ratio > 0.45f) & (ratio < 0.94f)

                               & (chromaDiff < 0.12f) & (grayRef32 > 35.0f);

                mask.setTo(0, shadow);

            }

            cv::morphologyEx(mask, mask, cv::MORPH_OPEN,

                cv::getStructuringElement(cv::MORPH_ELLIPSE, {5, 5}));

            // Kleine isolierte Komponenten entfernen (Rauschen / Flecken).
            cv::Mat labels, stats, centroids;

const int components = cv::connectedComponentsWithStats(

                mask, labels, stats, centroids, 8, CV_32S);

            cv::Mat cleaned = cv::Mat::zeros(mask.size(), CV_8UC1);

            for (int component = 1; component < components; ++component) {

                if (stats.at<int>(component, cv::CC_STAT_AREA) >= kMinBlobArea) {

                    cleaned.setTo(255, labels == component);

                }

            }

            mask = cleaned;

            cv::imshow("RGB - Detection", mask);

            // Remove black-key pixels from white-key scoring to avoid double counting.
            cv::Mat whiteMask = mask.clone();

const auto& keys = pianoLayout.getKeys();

            for (const auto& key : keys) {

                if (!key.isBlack) continue;

                cv::Rect zone = key.zone & imageBounds;

                if (zone.area() > 0) whiteMask(zone).setTo(0);

            }

            // RGB8.5 - Compare occupied ratios, not raw pixel counts.            // Black keys are smaller, so raw counts systematically favor whites.
const double minWhiteRatio = 0.05;

const double minBlackRatio = 0.08;

double bestWhiteRatio = 0.0;

double bestBlackRatio = 0.0;

const PianoKey* bestWhite = nullptr;

const PianoKey* bestBlack = nullptr;

double black01Ratio = 0.0;

double black02Ratio = 0.0;

            for (const auto& key : keys) {

const cv::Rect zone = key.zone & imageBounds;

                if (zone.area() <= 0) continue;

const cv::Mat& analysisMask = key.isBlack ? mask : whiteMask;

const double ratio = static_cast<double>(

                    cv::countNonZero(analysisMask(zone))) / zone.area();

                if (key.note == "BLACK_01") black01Ratio = ratio;

                if (key.note == "BLACK_02") black02Ratio = ratio;

                if (key.isBlack) {

                    if (ratio >= minBlackRatio && ratio > bestBlackRatio) {

                        bestBlackRatio = ratio;

                        bestBlack = &key;

                    }

                } else {

                    if (ratio >= minWhiteRatio && ratio > bestWhiteRatio) {

                        bestWhiteRatio = ratio;

                        bestWhite = &key;

                    }

                }

            }

            // RGB8.7: Eine ausreichend belegte schwarze Taste hat Vorrang.
            // Weiße Tasten sind deutlich breiter und können
            // Fußpixel um eine schwarze Taste herum erfassen.
const PianoKey* dominant = nullptr;

double dominantRatio = 0.0;

const double blackPriorityRatio = 0.18; // 18 % der schwarzen Tastenfläche

const double blackVsWhiteFactor = 0.60;

            if (bestBlack && bestBlackRatio >= blackPriorityRatio &&

                (!bestWhite || bestBlackRatio >= blackVsWhiteFactor * bestWhiteRatio)) {

                dominant = bestBlack;

                dominantRatio = bestBlackRatio;

            } else if (bestWhite) {

                dominant = bestWhite;

                dominantRatio = bestWhiteRatio;

            } else if (bestBlack) {

                dominant = bestBlack;

                dominantRatio = bestBlackRatio;

            }

            // RGB10.9: Unabhängige Kandidaten pro Taste, wie die Liste
            // detectedKeys der Astra-Kette. Unabhängig von der Anzahl der Blobs:
            // Zwei Füße können zur selben RGB-Komponente gehören.
struct ScoredKey { int index; double ratio; int pixels; };

            std::vector<ScoredKey> scored;

            for (size_t i = 0; i < keys.size(); ++i) {

const cv::Rect zone = keys[i].zone & imageBounds;

                if (zone.empty()) continue;

const cv::Mat& source = keys[i].isBlack ? mask : whiteMask;

const int pixels = cv::countNonZero(source(zone));

const double ratio = double(pixels) / zone.area();

                // Eine ausreichende Fläche UND einen ausreichenden Flächenanteil verlangen.
const int minPixels = keys[i].isBlack ? 90 : 160;

const double minRatio = keys[i].isBlack ? 0.12 : 0.075;

                if (pixels >= minPixels && ratio >= minRatio)

                    scored.push_back({static_cast<int>(i), ratio, pixels});

            }

            std::sort(scored.begin(), scored.end(),

                [](const ScoredKey& a, const ScoredKey& b) {

                    return a.ratio > b.ratio;

                });

            // Höchstens zwei Tasten. Verhindern, dass ein Fuß auf zwei
            // benachbarten Tasten als zwei Füße interpretiert wird.
constexpr double kMinKeyCenterDistancePx = 105.0;

            std::vector<int> candidates;

            for (const auto& item : scored) {

const cv::Rect z = keys[item.index].zone & imageBounds;

const cv::Point2d center(z.x + z.width / 2.0,

                                         z.y + z.height / 2.0);

bool separated = true;

                for (int selected : candidates) {

const cv::Rect other = keys[selected].zone & imageBounds;

const cv::Point2d otherCenter(other.x + other.width / 2.0,

                                                  other.y + other.height / 2.0);

                    if (cv::norm(center - otherCenter) < kMinKeyCenterDistancePx) {

                        separated = false;

                        break;

                    }

                }

                if (separated) candidates.push_back(item.index);

                if (candidates.size() == 2) break;

            }

            // Unabhängige Bestätigung: Ein zweiter Tastendruck ersetzt
            // den ersten nicht mehr. KeyStateManager verarbeitet RELEASE.
            std::vector<int> stableCandidates;

            for (size_t i = 0; i < keys.size(); ++i) {

const bool seen = std::find(candidates.begin(), candidates.end(),

                                            static_cast<int>(i)) != candidates.end();

                candidateFrames[i] = seen

                    ? std::min(candidateFrames[i] + 1, kSwitchConfirmationFrames)

                    : 0;

                if (seen && candidateFrames[i] >= kSwitchConfirmationFrames)

                    stableCandidates.push_back(static_cast<int>(i));

            }

            // Gleiche Verarbeitungskette wie bei Astra: Liste -> Auflösung -> Zustände -> Audio.
const auto resolved = conflictResolver.resolve(stableCandidates, keys);

const auto events = stateManager.update(resolved);

            for (const auto& event : events) {

                if (event.keyIndex < 0 ||

                    event.keyIndex >= static_cast<int>(active.size())) continue;

                if (event.type == KeyEventType::PRESS) {

                    active[event.keyIndex] = true;

                    // T5: Messung bis zum Audioaufruf, ohne
                    // die physische Verzögerung Fuß->Ton und die Aufnahmezeit.
                    const auto beforeAudio = std::chrono::steady_clock::now();
                    const double processingMs =
                        std::chrono::duration<double, std::milli>(
                            beforeAudio - processingStart).count();
                    if (audioReady) audio.play(noteMapper.toMusicalNote(event.note));
                    std::cout << "RGB10.9 PRESS " << event.note
                              << " | T5 Verarbeitung=" << std::fixed
                              << std::setprecision(2) << processingMs << " ms\n";

                } else if (event.type == KeyEventType::RELEASE) {

                    active[event.keyIndex] = false;

                    if (audioReady) audio.stop(noteMapper.toMusicalNote(event.note));

                    std::cout << "RGB10.9 RELEASE " << event.note << "\n";

                }

            }

            cv::Mat detectionView = rectified.clone();

            for (size_t i = 0; i < keys.size(); ++i) {

                if (!active[i]) continue;

const cv::Rect zone = keys[i].zone & imageBounds;

                if (zone.empty()) continue;

                cv::rectangle(detectionView, zone, {0, 0, 255}, 3);

                cv::putText(detectionView, keys[i].note,

                            {zone.x + 3, zone.y + 25},

                            cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 0, 255}, 2);

            }

            cv::imshow("RGB - Touches detectees", detectionView);

        }

const int key = cv::waitKey(1) & 0xFF;

        if (key == 'q' || key == 'Q') break;

        if (key == 'h' || key == 'H') {

            shadowFilterEnabled = !shadowFilterEnabled;

            stateManager.reset();

            std::fill(active.begin(), active.end(), false);

            std::fill(candidateFrames.begin(), candidateFrames.end(), 0);

            std::cout << "RGB10.9 shadow filter: "

                      << (shadowFilterEnabled ? "ON" : "OFF") << "\n";

        }

        if (key == 'c' || key == 'C') {

            referenceRGB = rectified.clone();

            cv::cvtColor(referenceRGB, grayReferenceCached, cv::COLOR_BGR2GRAY);

            cv::GaussianBlur(grayReferenceCached, grayReferenceCached, {5, 5}, 0);

            cv::Mat reference32, referenceSum, referenceChannels[3];

            referenceRGB.convertTo(reference32, CV_32FC3);

            cv::split(reference32, referenceChannels);

            referenceSum = referenceChannels[0] + referenceChannels[1]

                         + referenceChannels[2] + 3.0f;

            std::vector<cv::Mat> referenceNormalized(3);

            for (int channel = 0; channel < 3; ++channel)

                referenceNormalized[channel] = referenceChannels[channel] / referenceSum;

            cv::merge(referenceNormalized, referenceChromaCached);

            stateManager.reset();

            std::fill(active.begin(), active.end(), false);



            std::fill(candidateFrames.begin(), candidateFrames.end(), 0);

            std::cout << "RGB-Referenz aufgenommen.\n";

        }

        if (key == 's' || key == 'S') {

const bool saved = cv::imwrite(calibrationDir + "rgb_aruco_reference.png", frame);

            std::cout << (saved ? "ArUco-Referenzbild gespeichert.\n"

                                : "Fehler beim Speichern des Bildes.\n");

        }

    }

    camera.release();

    cv::destroyAllWindows();

    return 0;

}
