
#include "ArucoCalibration.h"

#include <iostream>

int main() {
    ArucoCalibration calibration(
        "tests/aruco/aruco_reference.yml",
        30
    );

    if (!calibration.loadReference()) {
        return 1;
    }

    std::cout
        << "ArUco-Modul erfolgreich initialisiert.\n"
        << "Benötigte Bilder: "
        << calibration.getRequiredFrames()
        << "\n";

    return 0;
}
