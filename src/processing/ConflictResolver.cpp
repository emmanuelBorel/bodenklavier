#include "ConflictResolver.h"

#include <algorithm>
#include <vector>

using namespace std;


vector<int> ConflictResolver::resolve(
    const vector<int>& detectedKeys,
    const vector<PianoKey>& keys
) const
{
    vector<int> result;


    // ========================================================
    // 1. Empfangene Indizes bereinigen
    // ========================================================

    vector<int> validDetectedKeys;

    for (int index : detectedKeys)
    {
        if (
            index >= 0
            &&
            index < static_cast<int>(keys.size())
        )
        {
            // Duplikate vermeiden
            if (
                find(
                    validDetectedKeys.begin(),
                    validDetectedKeys.end(),
                    index
                )
                ==
                validDetectedKeys.end()
            )
            {
                validDetectedKeys.push_back(index);
            }
        }
    }


    // ========================================================
    // 2. Alle erkannten schwarzen Tasten behalten
    // ========================================================

    for (int index : validDetectedKeys)
    {
        if (keys[index].isBlack)
        {
            result.push_back(index);
        }
    }


    // ========================================================
    // 3. Weiße Tasten prüfen
    // ========================================================

    for (int whiteIndex : validDetectedKeys)
    {
        if (keys[whiteIndex].isBlack)
        {
            continue;
        }


        bool conflictWithBlackKey = false;


        for (int blackIndex : validDetectedKeys)
        {
            if (!keys[blackIndex].isBlack)
            {
                continue;
            }


            const cv::Rect& whiteZone =
                keys[whiteIndex].zone;

            const cv::Rect& blackZone =
                keys[blackIndex].zone;


            // Geometrische Überschneidung zwischen
            // der weißen und der schwarzen Taste.
            cv::Rect intersection =
                whiteZone & blackZone;


            if (intersection.area() > 0)
            {
                conflictWithBlackKey = true;

                break;
            }
        }


        // Kein Konflikt mit einer erkannten schwarzen Taste:
        // Die weiße Taste bleibt erhalten.
        if (!conflictWithBlackKey)
        {
            result.push_back(whiteIndex);
        }
    }


    // ========================================================
    // 4. Stabile Reihenfolge beibehalten
    // ========================================================

    sort(
        result.begin(),
        result.end()
    );


    return result;
}