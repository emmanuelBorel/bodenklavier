#include "KeyStateManager.h"

#include <vector>

using namespace std;


KeyStateManager::KeyStateManager(
    const vector<PianoKey>& keys
)
    : keys(keys),

      stableState(
          keys.size(),
          false
      ),

      detectedFrames(
          keys.size(),
          0
      ),

      missingFrames(
          keys.size(),
          0
      ),

      pressConfirmationFrames(3),

      releaseConfirmationFrames(4)
{
}


vector<KeyEvent> KeyStateManager::update(
    const vector<int>& currentlyTouchedKeys
)
{
    vector<KeyEvent> events;


    // ========================================================
    // 1. Rohzustand dieses Bildes erstellen
    // ========================================================

    vector<bool> currentDetection(
        keys.size(),
        false
    );


    for (
        int index :
        currentlyTouchedKeys
    )
    {
        if (
            index >= 0
            &&
            index <
            static_cast<int>(
                keys.size()
            )
        )
        {
            currentDetection[index] =
                true;
        }
    }


    // ========================================================
    // 2. Jede Taste auswerten
    // ========================================================

    for (
        size_t i = 0;
        i < keys.size();
        ++i
    )
    {
        // ====================================================
        // TASTE IM AKTUELLEN BILD ERKANNT
        // ====================================================

        if (currentDetection[i])
        {
            detectedFrames[i]++;

            missingFrames[i] = 0;


            // ------------------------------------------------
            // Die Taste galt bisher
            // nicht als gedrückt.
            // ------------------------------------------------

            if (!stableState[i])
            {
                // Es sind mehrere aufeinanderfolgende Bilder nötig,
                // bevor PRESS bestätigt wird.

                if (
                    detectedFrames[i]
                    >=
                    pressConfirmationFrames
                )
                {
                    stableState[i] =
                        true;


                    KeyEvent event;

                    event.keyIndex =
                        static_cast<int>(i);

                    event.note =
                        keys[i].note;

                    event.type =
                        KeyEventType::PRESS;


                    events.push_back(
                        event
                    );


                    // Verhindern, dass der Zähler
                    // unnötig weiter ansteigt.
                    detectedFrames[i] =
                        pressConfirmationFrames;
                }
            }

            // ------------------------------------------------
            // Die Taste gilt bereits als gedrückt.
            // ------------------------------------------------

            else
            {
                KeyEvent event;

                event.keyIndex =
                    static_cast<int>(i);

                event.note =
                    keys[i].note;

                event.type =
                    KeyEventType::HOLD;


                events.push_back(
                    event
                );


                detectedFrames[i] =
                    pressConfirmationFrames;
            }
        }


        // ====================================================
        // TASTE IM AKTUELLEN BILD NICHT ERKANNT
        // ====================================================

        else
        {
            missingFrames[i]++;

            detectedFrames[i] = 0;


            // ------------------------------------------------
            // Falls sie als gedrückt galt,
            // RELEASE nicht sofort auslösen.
            // ------------------------------------------------

            if (stableState[i])
            {
                if (
                    missingFrames[i]
                    >=
                    releaseConfirmationFrames
                )
                {
                    stableState[i] =
                        false;


                    KeyEvent event;

                    event.keyIndex =
                        static_cast<int>(i);

                    event.note =
                        keys[i].note;

                    event.type =
                        KeyEventType::RELEASE;


                    events.push_back(
                        event
                    );


                    missingFrames[i] = 0;
                }
            }

            // ------------------------------------------------
            // Sie war bereits losgelassen.
            // ------------------------------------------------

            else
            {
                // Unbegrenztes Anwachsen des Zählers vermeiden.
                if (
                    missingFrames[i]
                    >
                    releaseConfirmationFrames
                )
                {
                    missingFrames[i] =
                        releaseConfirmationFrames;
                }
            }
        }
    }


    return events;
}


void KeyStateManager::reset()
{
    stableState.assign(
        keys.size(),
        false
    );


    detectedFrames.assign(
        keys.size(),
        0
    );


    missingFrames.assign(
        keys.size(),
        0
    );
}