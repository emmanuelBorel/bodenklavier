#include "TouchDetector.h"

#include <opencv2/opencv.hpp>
#include <vector>
#include <algorithm>

using namespace cv;
using namespace std;


TouchDetector::TouchDetector()
    : depthDifferenceThreshold(80),
      minimumChangedPixels(100)
{
}


void TouchDetector::setReferenceDepth(
    const Mat& depth
)
{
    if (depth.empty())
    {
        return;
    }

    depth.copyTo(referenceDepth);
}


bool TouchDetector::hasReference() const
{
    return !referenceDepth.empty();
}

void TouchDetector::clearReference()
{
    referenceDepth.release();
}


vector<int> TouchDetector::detectTouchedKeys(
    const Mat& currentDepth,
    const vector<PianoKey>& keys
) const
{
    vector<int> rawTouchedKeys;
    vector<int> filteredTouchedKeys;


    // ========================================================
    // SICHERHEIT
    // ========================================================

    if (
        !hasReference()
        ||
        currentDepth.empty()
    )
    {
        return filteredTouchedKeys;
    }


    if (
        currentDepth.size() != referenceDepth.size()
        ||
        currentDepth.type() != referenceDepth.type()
    )
    {
        return filteredTouchedKeys;
    }


    // ========================================================
    // ERKENNUNGSPARAMETER
    // ========================================================

    // Minimale Differenz zwischen leerer Matte und aktuellem Bild
    // Werte ungefähr in Millimetern.
    const int whiteDepthThreshold = 80;
    const int blackDepthThreshold = 55;

    // Minimaler Anteil veränderter Pixel.
    const float whiteChangedRatio = 0.10f;
    const float blackChangedRatio = 0.055f;

    // Der Erkennungsbereich der schwarzen Tasten wird leicht
    // vergrößert, um kleine Fehler bei der
    // Kalibrierung auszugleichen.
    const int blackPaddingX = 8;
    const int blackPaddingY = 5;

    // Abtastung
    const int samplingStep = 3;


    // ========================================================
    // 1. ROHERKENNUNG
    // ========================================================

    for (
        size_t i = 0;
        i < keys.size();
        ++i
    )
    {
        const PianoKey& key =
            keys[i];


        Rect zone =
            key.zone;


        // ----------------------------------------------------
        // Für schwarze Tasten:
        // kleiner zusätzlicher Rand für die Erkennung
        // ----------------------------------------------------

        if (key.isBlack)
        {
            zone.x -= blackPaddingX;

            zone.y -= blackPaddingY;

            zone.width +=
                2 * blackPaddingX;

            zone.height +=
                2 * blackPaddingY;
        }


        // Bereich auf die Bildabmessungen begrenzen
        zone &=
            Rect(
                0,
                0,
                currentDepth.cols,
                currentDepth.rows
            );


        if (
            zone.width <= 0
            ||
            zone.height <= 0
        )
        {
            continue;
        }


        int changedPixels = 0;
        int validPixels = 0;


        // ====================================================
        // PIXELANALYSE
        // ====================================================

        for (
            int y = zone.y;
            y < zone.y + zone.height;
            y += samplingStep
        )
        {
            const uint16_t* currentRow =
                currentDepth.ptr<uint16_t>(y);

            const uint16_t* referenceRow =
                referenceDepth.ptr<uint16_t>(y);


            for (
                int x = zone.x;
                x < zone.x + zone.width;
                x += samplingStep
            )
            {
                // ============================================
                // Weiße Taste:
                //
                // Pixel ignorieren, die
                // zu schwarzen Tasten gehören
                // ============================================

                if (!key.isBlack)
                {
                    bool insideBlackKey =
                        false;


                    for (
                        const PianoKey& otherKey :
                        keys
                    )
                    {
                        if (!otherKey.isBlack)
                        {
                            continue;
                        }


                        if (
                            otherKey.zone.contains(
                                Point(x, y)
                            )
                        )
                        {
                            insideBlackKey =
                                true;

                            break;
                        }
                    }


                    if (insideBlackKey)
                    {
                        continue;
                    }
                }


                const int currentValue =
                    static_cast<int>(
                        currentRow[x]
                    );


                const int referenceValue =
                    static_cast<int>(
                        referenceRow[x]
                    );


                // Ungültiger Tiefenwert
                if (
                    currentValue == 0
                    ||
                    referenceValue == 0
                )
                {
                    continue;
                }


                validPixels++;


                const int difference =
                    referenceValue
                    -
                    currentValue;


                const int threshold =
                    key.isBlack
                        ? blackDepthThreshold
                        : whiteDepthThreshold;


                if (
                    difference >
                    threshold
                )
                {
                    changedPixels++;
                }
            }
        }


        // ====================================================
        // BERECHNUNG DES ANTEILS
        // ========================================================

        if (validPixels == 0)
        {
            continue;
        }


        const float changedRatio =
            static_cast<float>(
                changedPixels
            )
            /
            static_cast<float>(
                validPixels
            );


        const float requiredRatio =
            key.isBlack
                ? blackChangedRatio
                : whiteChangedRatio;


        if (
            changedRatio >= requiredRatio
        )
        {
            rawTouchedKeys.push_back(
                static_cast<int>(i)
            );
        }
    }


    // ========================================================
    // 2. VORRANG FÜR SCHWARZE TASTEN
    // ========================================================

    for (
        int index :
        rawTouchedKeys
    )
    {
        const PianoKey& currentKey =
            keys[index];


        // ----------------------------------------------------
        // Jede erkannte schwarze Taste bleibt erhalten
        // ----------------------------------------------------

        if (currentKey.isBlack)
        {
            filteredTouchedKeys.push_back(
                index
            );

            continue;
        }


        bool suppressWhite =
            false;


        // ----------------------------------------------------
        // Eine nahe erkannte schwarze Taste suchen
        // ----------------------------------------------------

        for (
            int otherIndex :
            rawTouchedKeys
        )
        {
            const PianoKey& blackKey =
                keys[otherIndex];


            if (!blackKey.isBlack)
            {
                continue;
            }


            // Horizontaler Mittelpunkt der schwarzen Taste
            const int blackCenterX =
                blackKey.zone.x
                +
                blackKey.zone.width / 2;


            // Wenn sich der Mittelpunkt der schwarzen Taste
            // horizontal innerhalb der weißen Taste befindet,
            // hat die schwarze Taste Vorrang.
            if (
                blackCenterX
                    >=
                currentKey.zone.x
                &&
                blackCenterX
                    <
                currentKey.zone.x
                +
                currentKey.zone.width
            )
            {
                suppressWhite =
                    true;

                break;
            }


            // ------------------------------------------------
            // Da eine schwarze Taste häufig zwischen
            // zwei weißen Tasten liegt, wird auch
            // die geometrische Überschneidung geprüft.
            // ------------------------------------------------

            Rect overlap =
                currentKey.zone
                &
                blackKey.zone;


            if (
                overlap.area() > 0
            )
            {
                suppressWhite =
                    true;

                break;
            }
        }


        if (!suppressWhite)
        {
            filteredTouchedKeys.push_back(
                index
            );
        }
    }


    return filteredTouchedKeys;
}