
#include <OpenNI.h>
#include <opencv2/opencv.hpp>
#include <opencv2/aruco.hpp>

#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

constexpr int OUTPUT_WIDTH = 1275;
constexpr int OUTPUT_HEIGHT = 400;

const std::string CONFIG_PATH =
    "tests/aruco/aruco_reference.yml";

struct Reference {
    int id;
    cv::Point2f local;
};

cv::Point2f markerCenter(
    const std::vector<cv::Point2f>& corners
) {
    cv::Point2f center(0, 0);
    for (const auto& p : corners) {
        center += p;
    }
    return center * 0.25f;
}

bool isFinite(const cv::Point2f& p) {
    return std::isfinite(p.x) &&
           std::isfinite(p.y);
}

} // namespace

int main() {
    using namespace openni;

    // 1. Gespeicherte Kalibrierung laden
    cv::FileStorage fs(CONFIG_PATH, cv::FileStorage::READ);

    if (!fs.isOpened()) {
        std::cerr << "Lesen fehlgeschlagen: "
                  << CONFIG_PATH << "\n";
        return 1;
    }

    std::map<int, cv::Point2f> references;

    cv::FileNode nodes = fs["corners"];

    for (const auto& node : nodes) {
        int id = static_cast<int>(node["id"]);
        float x = static_cast<float>(
            static_cast<double>(node["local_x"])
        );
        float y = static_cast<float>(
            static_cast<double>(node["local_y"])
        );

        references[id] = cv::Point2f(x, y);
    }

    fs.release();

    if (references.size() != 4) {
        std::cerr << "Referenz unvollständig.\n";
        return 1;
    }

    std::cout << "ArUco-Referenz geladen:\n";

    for (const auto& [id, point] : references) {
        std::cout << "ID " << id
                  << " -> (" << point.x
                  << ", " << point.y << ")\n";
    }

    // 2. Astra initialisieren
    if (OpenNI::initialize() != STATUS_OK) {
        std::cerr << "OpenNI-Fehler\n";
        return 1;
    }

    Device device;

    if (device.open(ANY_DEVICE) != STATUS_OK) {
        std::cerr << "Kamera nicht gefunden\n";
        OpenNI::shutdown();
        return 1;
    }

    VideoStream colorStream;

    if (colorStream.create(device, SENSOR_COLOR) != STATUS_OK ||
        colorStream.start() != STATUS_OK) {
        std::cerr << "RGB-Fehler\n";
        colorStream.destroy();
        device.close();
        OpenNI::shutdown();
        return 1;
    }

    auto dictionary =
        cv::aruco::getPredefinedDictionary(
            cv::aruco::DICT_4X4_50
        );

    cv::aruco::ArucoDetector detector(dictionary);

    std::cout
        << "\nQ : Beenden\n"
        << "S : Kontrollaufnahme speichern\n";

    while (true) {
        VideoFrameRef frame;

        if (colorStream.readFrame(&frame) != STATUS_OK ||
            !frame.isValid()) {
            continue;
        }

        cv::Mat rgb(
            frame.getHeight(),
            frame.getWidth(),
            CV_8UC3,
            const_cast<void*>(frame.getData()),
            frame.getStrideInBytes()
        );

        cv::Mat bgr;
        cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);

        // Gleiche Verarbeitung wie in aruco_calibration.cpp
        cv::Mat flipped;
        cv::flip(bgr, flipped, 1);

        std::vector<int> ids;
        std::vector<std::vector<cv::Point2f>> corners;

        detector.detectMarkers(flipped, corners, ids);

        // Zu den ursprünglichen RGB-Koordinaten zurückkehren
        const float width = static_cast<float>(bgr.cols);

        for (auto& marker : corners) {
            for (auto& p : marker) {
                p.x = width - 1.0f - p.x;
            }
        }

        std::map<int, std::vector<cv::Point2f>> detected;

        for (size_t i = 0; i < ids.size(); ++i) {
            if (references.count(ids[i])) {
                detected[ids[i]] = corners[i];
            }
        }

        cv::Mat display = bgr.clone();

        // Physische Reihenfolge:
        // hinten links, hinten rechts,
        // vorne rechts, vorne links
        const std::array<int, 4> orderedIds = {
            0, 1, 2, 3
        };

        std::vector<cv::Point2f> matCorners;
        bool complete = true;

        // 3. Ecken der Matte rekonstruieren
        for (int id : orderedIds) {
            auto it = detected.find(id);

            if (it == detected.end()) {
                complete = false;
                break;
            }

            const auto& pts = it->second;

            // Gleiche lokale Konvention wie beim
            // Speichern der Referenz.
            std::vector<cv::Point2f> local = {
                {0, 0},
                {1, 0},
                {1, 1},
                {0, 1}
            };

            cv::Mat H = cv::getPerspectiveTransform(
                local, pts
            );

            std::vector<cv::Point2f> projected;

            cv::perspectiveTransform(
                std::vector<cv::Point2f>{references.at(id)},
                projected,
                H
            );

            if (projected.empty() ||
                !isFinite(projected[0])) {
                complete = false;
                break;
            }

            matCorners.push_back(projected[0]);

            cv::Point2f center = markerCenter(pts);

            cv::circle(
                display, center, 5,
                cv::Scalar(255, 0, 0), -1
            );

            cv::putText(
                display,
                "ID " + std::to_string(id),
                center + cv::Point2f(8, -8),
                cv::FONT_HERSHEY_SIMPLEX,
                0.6,
                cv::Scalar(255, 255, 0),
                2
            );
        }

        // 4. Umriss zeichnen und entzerren
        if (complete && matCorners.size() == 4) {
            for (int i = 0; i < 4; ++i) {
                cv::line(
                    display,
                    matCorners[i],
                    matCorners[(i + 1) % 4],
                    cv::Scalar(0, 255, 0),
                    2
                );

                cv::circle(
                    display,
                    matCorners[i],
                    6,
                    cv::Scalar(0, 0, 255),
                    -1
                );

                cv::putText(
                    display,
                    "P" + std::to_string(i + 1),
                    matCorners[i] + cv::Point2f(8, 0),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.6,
                    cv::Scalar(0, 255, 255),
                    2
                );
            }

            std::vector<cv::Point2f> target = {
                {0, 0},
                {OUTPUT_WIDTH - 1.0f, 0},
                {OUTPUT_WIDTH - 1.0f,
                 OUTPUT_HEIGHT - 1.0f},
                {0, OUTPUT_HEIGHT - 1.0f}
            };

            cv::Mat Hmat = cv::getPerspectiveTransform(
                matCorners, target
            );

            cv::Mat rectified;

            cv::warpPerspective(
                bgr,
                rectified,
                Hmat,
                cv::Size(OUTPUT_WIDTH, OUTPUT_HEIGHT)
            );

            cv::imshow("Entzerrte Matte", rectified);
        }

        cv::putText(
            display,
            "ArUco: " + std::to_string(detected.size()) +
            "/4",
            cv::Point(10, 30),
            cv::FONT_HERSHEY_SIMPLEX,
            0.7,
            complete
                ? cv::Scalar(0, 255, 0)
                : cv::Scalar(0, 0, 255),
            2
        );

        cv::imshow("Automatische Kalibrierung", display);

        int key = cv::waitKey(1);

        if (key == 'q' || key == 'Q') {
            break;
        }

        if (key == 's' || key == 'S') {
            cv::imwrite(
                "tests/aruco/aruco_auto_capture.png",
                display
            );

            std::cout << "Aufnahme gespeichert.\n";
        }
    }

    colorStream.stop();
    colorStream.destroy();
    device.close();
    OpenNI::shutdown();
    cv::destroyAllWindows();

    return 0;
}
