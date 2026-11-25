#include "MatCalibration.h"

// Initialisiert die Abmessungen der Matte in Zentimetern.
MatCalibration::MatCalibration(float lengthCm,float widthCm)
    : matLengthCm(lengthCm),
      matWidthCm(widthCm) {
}

// Fügt eine erkannte Bildecke hinzu.
// Reihenfolge: oben links, oben rechts, unten rechts, unten links.
void MatCalibration::addCorner(const cv::Point2f& point) {
    // Vier Punkte reichen für eine perspektivische Transformation.
    if (corners.size() < 4) {
        corners.push_back(point);
    }
}

// Löscht die vorhandenen Punkte für eine erneute Kalibrierung.
void MatCalibration::reset() {
    corners.clear();
}

// Prüft, ob die vier erforderlichen Ecken erfasst wurden.
bool MatCalibration::isCalibrated() const {
    return corners.size() == 4;
}

// Gibt eine schreibgeschützte Referenz zurück, um eine Kopie zu vermeiden.
const std::vector<cv::Point2f>&
MatCalibration::getCorners() const {
    return corners;
}

// Berechnet die Matrix, um die Ansicht der Matte zu entzerren und sie
// auf ein rechteckiges Bild mit den gewünschten Abmessungen abzubilden.
cv::Mat MatCalibration::computeHomography(
    int outputWidth,
    int outputHeight) {

    // Die Berechnung erfordert alle vier Ecken.
    if (!isCalibrated()) {
        return cv::Mat();
    }

    // Zugehörige Ecken im Zielbild. Sie folgen derselben
    // Reihenfolge wie die mit addCorner() erfassten Punkte.
    std::vector<cv::Point2f> destination = {
        {0.0f, 0.0f},
        {(float)outputWidth, 0.0f},
        {(float)outputWidth, (float)outputHeight},
        {0.0f, (float)outputHeight}
    };

    // Erzeugt die perspektivische Transformationsmatrix 3 x 3.
    return cv::getPerspectiveTransform(
        corners,
        destination
    );
}
