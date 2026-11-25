#include <OpenNI.h>
#include <opencv2/opencv.hpp>

#include <iostream>
#include <string>
#include <vector>
#include <unistd.h>
#include <chrono>

#include "MatCalibration.h"
#include "PianoLayout.h"
#include "TouchDetector.h"
#include "KeyStateManager.h"
#include "AudioEngine.h"
#include "ConflictResolver.h"
#include "NoteMapper.h"
#include "ArucoCalibration.h"

using namespace openni;
using namespace std;
using namespace cv;


// ============================================================
// Globale Objekte
// ============================================================

MatCalibration calibration;
TouchDetector touchDetector;
ConflictResolver conflictResolver;
NoteMapper noteMapper;


// ============================================================
// Letztes entzerrtes Tiefenbild
//
// Es wird hier gespeichert, damit mit der Taste C
// die leere Matte als Tiefenreferenz erfasst werden kann.
// ============================================================

Mat latestRectifiedDepth;


// ============================================================
// Maus-Callback für die Kalibrierung
// ============================================================

void mouseCallback(
    int event,
    int x,
    int y,
    int flags,
    void* userdata)
{
    if (event == EVENT_LBUTTONDOWN)
    {
        if (!calibration.isCalibrated())
        {
            calibration.addCorner(
                Point2f(
                    static_cast<float>(x),
                    static_cast<float>(y)
                )
            );

            cout
                << "Kalibrierungspunkt hinzugefügt : "
                << x
                << ", "
                << y
                << endl;
        }
    }
}


// ============================================================
// MAIN
// ============================================================

int main()
{
    // ========================================================
    // 1. OPENNI INITIALISIEREN
    // ========================================================

    if (OpenNI::initialize() != STATUS_OK)
    {
        cerr
            << "Fehler bei der OpenNI-Initialisierung : "
            << OpenNI::getExtendedError()
            << endl;

        return 1;
    }


    Device device;


    if (device.open(ANY_DEVICE) != STATUS_OK)
    {
        cerr
            << "Fehler beim Oeffnen der Kamera : "
            << OpenNI::getExtendedError()
            << endl;

        OpenNI::shutdown();

        return 1;
    }


    // ========================================================
    // 2. TIEFENSTREAM
    // ========================================================

    VideoStream depthStream;


    if (
        depthStream.create(
            device,
            SENSOR_DEPTH
        ) != STATUS_OK
    )
    {
        cerr
            << "Fehler beim Erstellen des Tiefenstreams."
            << endl;

        device.close();
        OpenNI::shutdown();

        return 1;
    }


    if (depthStream.start() != STATUS_OK)
    {
        cerr
            << "Fehler beim Starten des Tiefenstreams."
            << endl;

        depthStream.destroy();

        device.close();

        OpenNI::shutdown();

        return 1;
    }


    // ========================================================
    // 3. RGB-STREAM
    // ========================================================

    VideoStream colorStream;

    bool colorAvailable = false;


    if (device.hasSensor(SENSOR_COLOR))
    {
        if (
            colorStream.create(
                device,
                SENSOR_COLOR
            ) == STATUS_OK
        )
        {
            if (
                colorStream.start()
                == STATUS_OK
            )
            {
                colorAvailable = true;

                cout
                    << "Farbstrom gestartet."
                    << endl;
            }
            else
            {
                cerr
                    << "Starten fehlgeschlagen: "
                    << "Farbstrom."
                    << endl;
            }
        }
        else
        {
            cerr
                << "Erstellen fehlgeschlagen: "
                << "Farbstrom."
                << endl;
        }
    }
    else
    {
        cerr
            << "Kein Farbsensor erkannt."
            << endl;
    }


    // ========================================================
    // 4. REGISTRATION DEPTH -> RGB
    // ========================================================

    bool registrationEnabled = false;


    if (colorAvailable)
    {
        if (
            device.isImageRegistrationModeSupported(
                IMAGE_REGISTRATION_DEPTH_TO_COLOR
            )
        )
        {
            Status rc =
                device.setImageRegistrationMode(
                    IMAGE_REGISTRATION_DEPTH_TO_COLOR
                );


            if (rc == STATUS_OK)
            {
                registrationEnabled = true;

                cout
                    << "Image registration "
                    << "DEPTH_TO_COLOR aktiviert."
                    << endl;
            }
            else
            {
                cerr
                    << "Bildregistrierung konnte nicht aktiviert werden : "
                    << OpenNI::getExtendedError()
                    << endl;
            }
        }
        else
        {
            cerr
                << "IMAGE_REGISTRATION_DEPTH_TO_COLOR "
                << "nicht unterstützt."
                << endl;
        }
    }


    // ========================================================
    // 5. FENSTER
    // ========================================================

    const string colorWindow =
        "Bodenklavier - RGB-Kalibrierung";

    const string depthWindow =
        "Bodenklavier - Depth";

    const string rectifiedWindow =
        "Bodenklavier - Entzerrte Matte";


    if (colorAvailable)
    {
        namedWindow(
            colorWindow,
            WINDOW_AUTOSIZE
        );


        setMouseCallback(
            colorWindow,
            mouseCallback,
            nullptr
        );
    }


    namedWindow(
        depthWindow,
        WINDOW_AUTOSIZE
    );


    // ========================================================
    // 6. TERMINALAUSGABEN
    // ========================================================

    cout << endl;

    cout
        << "=========================================="
        << endl;

    cout
        << "        BODENKLAVIER - 3D-SYSTEM         "
        << endl;

    cout
        << "=========================================="
        << endl;

    cout << endl;


    if (colorAvailable)
    {
        cout
            << "Die 4 Ecken der Matte anklicken "
            << "im RGB-Fenster:"
            << endl;

        cout
            << "1. Ecke oben links"
            << endl;

        cout
            << "2. Ecke oben rechts"
            << endl;

        cout
            << "3. Ecke unten rechts"
            << endl;

        cout
            << "4. Ecke unten links"
            << endl;
    }


    cout << endl;


    cout
        << "Registration : "
        << (
            registrationEnabled
                ? "ON"
                : "OFF"
        )
        << endl;


    cout << endl;

    cout
        << "Bedienung:"
        << endl;

    cout
        << "C = leere Matte aufnehmen "
        << "als Tiefenreferenz"
        << endl;

    cout
        << "R = Kalibrierung neu starten"
        << endl;

    cout
        << "Q = Beenden"
        << endl;

    cout << endl;


    // ========================================================
    // 7. FRAMES
    // ========================================================

    VideoFrameRef depthFrame;
    VideoFrameRef colorFrame;


    // ========================================================
    // 8. HAUPTSCHLEIFE
    // ========================================================

    KeyStateManager* keyStateManager =
        nullptr;


   AudioEngine audioEngine;

if (
    !audioEngine.initialize(
        "media/sounds_piano"
    )
)
{
    cerr
        << "Audio nicht verfuegbar."
        << endl;
}
else
{
    const vector<string> whiteAudioNotes = {
        "C4",
        "D4",
        "E4",
        "F4",
        "G4",
        "A4",
        "B4",

        "C5",
        "D5",
        "E5",
        "F5",
        "G5",
        "A5",
        "B5"
    };

    for (
        const string& note :
        whiteAudioNotes
    )
    {
        audioEngine.loadSound(
            note,
            note + ".wav"
        );
    }

    const vector<string> blackAudioNotes = {
        "Cs4",
        "Ds4",
        "Fs4",
        "Gs4",
        "As4",

        "Cs5",
        "Ds5",
        "Fs5",
        "Gs5",
        "As5"
    };

    for (
        const string& note :
        blackAudioNotes
    )
    {
        audioEngine.loadSound(
            note,
            note + ".wav"
        );
    }
}
    ArucoCalibration arucoCalibration(
        "tests/aruco/aruco_reference.yml",
        30
    );

    bool arucoAvailable = arucoCalibration.loadReference();

    bool manualCalibrationMode = !arucoAvailable;

    auto calibrationStart = std::chrono::steady_clock::now();

    while (true)
    {
        // ====================================================
        // DEPTH
        // ====================================================

        if (
            depthStream.readFrame(
                &depthFrame
            ) != STATUS_OK
            ||
            !depthFrame.isValid()
        )
        {
            continue;
        }


        const int depthWidth =
            depthFrame.getWidth();

        const int depthHeight =
            depthFrame.getHeight();


        const DepthPixel* depthData =
            static_cast<const DepthPixel*>(
                depthFrame.getData()
            );


        Mat depth16(
            depthHeight,
            depthWidth,
            CV_16U,
            const_cast<DepthPixel*>(
                depthData
            )
        );


        // ====================================================
        // TIEFENBILDANZEIGE
        // ====================================================

        Mat depth8;


        depth16.convertTo(
            depth8,
            CV_8U,
            255.0 / 4000.0
        );


        Mat depthColored;


        applyColorMap(
            depth8,
            depthColored,
            COLORMAP_JET
        );


        putText(
            depthColored,

            registrationEnabled
                ? "Registration: ON"
                : "Registration: OFF",

            Point(20, 40),

            FONT_HERSHEY_SIMPLEX,

            0.7,

            Scalar(
                255,
                255,
                255
            ),

            2
        );


        if (touchDetector.hasReference())
        {
            putText(
                depthColored,

                "Tiefenreferenz: OK",

                Point(20, 70),

                FONT_HERSHEY_SIMPLEX,

                0.7,

                Scalar(
                    0,
                    255,
                    0
                ),

                2
            );
        }
        else
        {
            putText(
                depthColored,

                "Tiefenreferenz: NEIN",

                Point(20, 70),

                FONT_HERSHEY_SIMPLEX,

                0.7,

                Scalar(
                    0,
                    255,
                    255
                ),

                2
            );
        }


        imshow(
            depthWindow,
            depthColored
        );


        // ====================================================
        // RGB
        // ====================================================

        if (colorAvailable)
        {
            if (
                colorStream.readFrame(
                    &colorFrame
                ) == STATUS_OK
                &&
                colorFrame.isValid()
            )
            {
                const int colorWidth =
                    colorFrame.getWidth();

                const int colorHeight =
                    colorFrame.getHeight();


                const RGB888Pixel* colorData =
                    static_cast<
                        const RGB888Pixel*
                    >(
                        colorFrame.getData()
                    );


                Mat rgb(
                    colorHeight,
                    colorWidth,
                    CV_8UC3,
                    const_cast<RGB888Pixel*>(
                        colorData
                    )
                );


                Mat bgr;


                cvtColor(
                    rgb,
                    bgr,
                    COLOR_RGB2BGR
                );


                // ============================================
                // Bild ohne Einblendungen
                // ============================================

                Mat cleanBgr =
                    bgr.clone();

                // ============================================
                // AUTOMATISCHE ARUCO-KALIBRIERUNG
                // ============================================

                if (arucoAvailable &&
                    !manualCalibrationMode &&
                    !calibration.isCalibrated())
                {
                    if (arucoCalibration.processFrame(cleanBgr))
                    {
                        const auto detectedCorners =
                            arucoCalibration.getCorners();

                        if (detectedCorners.size() == 4)
                        {
                            calibration.reset();

                            for (const auto& corner : detectedCorners)
                            {
                                calibration.addCorner(corner);
                            }

                            auto calibrationEnd = std::chrono::steady_clock::now();

                            double calibrationDuration =
                                std::chrono::duration<double>(
                                    calibrationEnd - calibrationStart
                                ).count();

                            cout << "====================================" << endl;
                            cout << "ARUCO-KALIBRIERUNG ABGESCHLOSSEN" << endl;
                            cout << "Dauer: " << calibrationDuration << " Sekunden" << endl;
                            int total = arucoCalibration.getTotalFrames();
                            int incomplete = arucoCalibration.getIncompleteFrames();

                            double detectionRate = total > 0
                                ? 100.0 * (total - incomplete) / total
                                : 0.0;

                            cout << "Analysierte Bilder: " << total << endl;
                            cout << "Unvollstaendige Bilder: " << incomplete << endl;
                            cout << "Anteil gueltiger Bilder: "
                                 << detectionRate << " %" << endl;

                            auto misses = arucoCalibration.getMarkerMisses();

                            cout << "Fehlende Marker pro Bild:" << endl;

                            for (int id = 0; id < 4; ++id)
                            {
                                cout << "ArUco ID " << id
                                     << " : " << misses[id]
                                     << " Bilder" << endl;
                            }
                            cout << "====================================" << endl;

                            cout << "Automatische ArUco-Kalibrierung erfolgreich."
                                << endl;

                            cout << "Matte automatisch entzerrt."
                                << endl;
                        }
                    }
                }


                // ============================================
                // KALIBRIERUNGSPUNKTE
                // ============================================

                const auto& corners =
                    calibration.getCorners();


                for (
                    size_t i = 0;
                    i < corners.size();
                    ++i
                )
                {
                    circle(
                        bgr,
                        corners[i],
                        8,
                        Scalar(
                            0,
                            0,
                            255
                        ),
                        -1
                    );


                    putText(
                        bgr,

                        to_string(
                            i + 1
                        ),

                        corners[i]
                            +
                        Point2f(
                            10,
                            -10
                        ),

                        FONT_HERSHEY_SIMPLEX,

                        0.8,

                        Scalar(
                            0,
                            0,
                            255
                        ),

                        2
                    );
                }


                // ============================================
                // KALIBRIERUNG ABGESCHLOSSEN
                // ============================================

                if (corners.size() == 4)
                {
                    // ========================================
                    // Umriss der Matte zeichnen
                    // ========================================

                    for (
                        int i = 0;
                        i < 4;
                        ++i
                    )
                    {
                        line(
                            bgr,

                            corners[i],

                            corners[
                                (i + 1) % 4
                            ],

                            Scalar(
                                0,
                                255,
                                255
                            ),

                            2
                        );
                    }


                    putText(
                        bgr,

                        "CALIBRATION OK",

                        Point(20, 40),

                        FONT_HERSHEY_SIMPLEX,

                        1.0,

                        Scalar(
                            0,
                            255,
                            0
                        ),

                        2
                    );


                    // ========================================
                    // ABMESSUNGEN DER ENTZERRTEN MATTE
                    //
                    // 255 cm x 80 cm
                    // ungefähr 5 Pixel / cm
                    // ========================================

                    const int rectifiedWidth =
                        1275;

                    const int rectifiedHeight =
                        400;


                    // ========================================
                    // HOMOGRAFIE
                    // ========================================

                    Mat H =
                        calibration.computeHomography(
                            rectifiedWidth,
                            rectifiedHeight
                        );


                    if (!H.empty())
                    {
                        // ====================================
                        // RGB-ENTZERRUNG
                        // ====================================

                        Mat rectifiedMat;


                        warpPerspective(
                            cleanBgr,

                            rectifiedMat,

                            H,

                            Size(
                                rectifiedWidth,
                                rectifiedHeight
                            )
                        );


                        // ====================================
                        // TIEFENBILDENTZERRUNG
                        //
                        // INTER_NEAREST ist wichtig, um
                        // die Tiefenwerte nicht zu interpolieren.
                        // ====================================

                        Mat rectifiedDepth;


                        warpPerspective(
                            depth16,

                            rectifiedDepth,

                            H,

                            Size(
                                rectifiedWidth,
                                rectifiedHeight
                            ),

                            INTER_NEAREST
                        );


                        // ====================================
                        // Das letzte entzerrte Tiefenbild
                        // speichern.
                        // ====================================

                        rectifiedDepth.copyTo(
                            latestRectifiedDepth
                        );


                        // ====================================
                        // ERZEUGUNG DER 24 TASTEN
                        // ====================================

                        PianoLayout pianoLayout(
                            rectifiedWidth,
                            rectifiedHeight
                        );


                        const vector<PianoKey>& pianoKeys =
                            pianoLayout.getKeys();


                        if (keyStateManager == nullptr)
                        {
                            keyStateManager =
                                new KeyStateManager(
                                    pianoKeys
                                );

                            cout
                                << "KeyStateManager initialisiert."
                                << endl;
                        }


                        // ====================================
                        // TASTENERKENNUNG
                        // ====================================
                        auto detectionStart = std::chrono::steady_clock::now();

                        vector<int> detectedKeys;


                        if (
                            touchDetector.hasReference()
                        )
                        {
                            detectedKeys =
                                touchDetector
                                .detectTouchedKeys(
                                    rectifiedDepth,
                                    pianoKeys
                                );
                        }


                        // ====================================
                        // AUFLÖSUNG RÄUMLICHER KONFLIKTE
                        // ====================================

                        vector<int> touchedKeys =
                            conflictResolver.resolve(
                                detectedKeys,
                                pianoKeys
                            );


                        // ====================================
                        // TASTENEREIGNISSE
                        // ====================================

                        vector<KeyEvent> keyEvents;


                        if (keyStateManager != nullptr)
                        {
                            keyEvents =
                                keyStateManager->update(
                                    touchedKeys
                                );
                        }


                        for (
                            const KeyEvent& event :
                            keyEvents
                        )
                        {
                            if (
                                event.type ==
                                KeyEventType::PRESS
                            )
                            {
                                cout
                                    << "PRESS : "
                                    << event.note
                                    << endl;
                                //Physische Kennung in eine musikalische Note umwandeln
                                string musicalNote =
                                noteMapper.toMusicalNote(
                                    event.note
                                );
                                auto audioCallTime = std::chrono::steady_clock::now();

                                double latencyMs =
                                    std::chrono::duration<double, std::milli>(
                                        audioCallTime - detectionStart
                                    ).count();

                                cout << "[T5] Note : " << musicalNote
                                    << " | Verarbeitungslatenz : "
                                    << latencyMs << " ms" << endl;

                                audioEngine.play(musicalNote);
                            }
                            else if (
                                event.type ==
                                KeyEventType::RELEASE
                            )
                            {
                                cout
                                    << "RELEASE : "
                                    << event.note
                                    << endl;
                                //Dieselbe Zuordnung verwenden, um den Klang zu stoppen
                                string musicalNote = 
                                noteMapper.toMusicalNote(
                                    event.note
                                );

                                audioEngine.stop(
                                    musicalNote
                                );
                            }
                        }


                        // ====================================
                        // Normale Bereiche zeichnen
                        // ====================================

                        pianoLayout.draw(
                            rectifiedMat
                        );


                        // ====================================
                        // Erkannte Tasten
                        // grün zeichnen
                        // ====================================

                        for (
                            int index
                            :
                            touchedKeys
                        )
                        {
                            if (
                                index >= 0
                                &&
                                index
                                    <
                                static_cast<int>(
                                    pianoKeys.size()
                                )
                            )
                            {
                                rectangle(
                                    rectifiedMat,

                                    pianoKeys[
                                        index
                                    ].zone,

                                    Scalar(
                                        0,
                                        255,
                                        0
                                    ),

                                    4
                                );
                            }
                        }


                        // ====================================
                        // Status der Referenz anzeigen
                        // ====================================

                        if (
                            touchDetector.hasReference()
                        )
                        {
                            putText(
                                rectifiedMat,

                                "TIEFENREFERENZ OK",

                                Point(
                                    20,
                                    30
                                ),

                                FONT_HERSHEY_SIMPLEX,

                                0.7,

                                Scalar(
                                    0,
                                    255,
                                    0
                                ),

                                2
                            );
                        }
                        else
                        {
                            putText(
                                rectifiedMat,

                                "C DRUECKEN: LEERE MATTE",

                                Point(
                                    20,
                                    30
                                ),

                                FONT_HERSHEY_SIMPLEX,

                                0.7,

                                Scalar(
                                    0,
                                    255,
                                    255
                                ),

                                2
                            );
                        }


                        // ====================================
                        // Entzerrte Matte anzeigen
                        // ====================================

                        imshow(
                            rectifiedWindow,
                            rectifiedMat
                        );
                    }
                }
                else
                {
                    // ========================================
                    // Kalibrierung noch nicht abgeschlossen
                    // ========================================

                    string message =
                        "Naechste Ecke: "
                        +
                        to_string(
                            corners.size()
                            + 1
                        )
                        +
                        "/4";


                    putText(
                        bgr,

                        message,

                        Point(
                            20,
                            40
                        ),

                        FONT_HERSHEY_SIMPLEX,

                        0.8,

                        Scalar(
                            0,
                            255,
                            255
                        ),

                        2
                    );
                }


                // ============================================
                // RGB-Bild anzeigen
                // ============================================

                imshow(
                    colorWindow,
                    bgr
                );
            }
        }


        // ====================================================
        // TASTATUR
        // ====================================================

        char c =
            static_cast<char>(
                waitKey(1)
            );


        // ====================================================
        // Q = BEENDEN
        // ====================================================

        if (
            c == 'q'
            ||
            c == 'Q'
        )
        {
            break;
        }

        // ============================================
        // A = AUTOMATISCHE ARUCO-NEUKALIBRIERUNG
        // ============================================

        if (c == 'a' || c == 'A')
        {
            if (!arucoAvailable)
            {
                cout << "ArUco-Referenz nicht verfügbar." << endl;
            }
            else
            {
                calibration.reset();
                arucoCalibration.reset();
                calibrationStart = std::chrono::steady_clock::now();

                manualCalibrationMode = false;

                touchDetector.clearReference();
                latestRectifiedDepth.release();

                if (keyStateManager != nullptr)
                {
                    delete keyStateManager;
                    keyStateManager = nullptr;
                }

                destroyWindow(rectifiedWindow);

                cout << "Automatische ArUco-Neukalibrierung..."
                    << endl;
                cout << "Warten auf 30 gültige Bilder."
                    << endl;
            }
        }

        // ============================================
        // M = MANUELLE KALIBRIERUNG
        // ============================================

        if (c == 'm' || c == 'M')
        {
            manualCalibrationMode = true;

            calibration.reset();
            arucoCalibration.reset();

            touchDetector.clearReference();
            latestRectifiedDepth.release();

            if (keyStateManager != nullptr)
            {
                delete keyStateManager;
                keyStateManager = nullptr;
            }

            destroyWindow(rectifiedWindow);

            cout << "Manuelle Kalibrierung aktiviert."
                << endl;

            cout << "Die 4 Ecken der Matte anklicken."
                << endl;
        }


        // ====================================================
        // R = KALIBRIERUNG ZURÜCKSETZEN
        // ====================================================

        if (
            c == 'r'|| c == 'R')
        {
            calibration.reset();
            arucoCalibration.reset();

            //Stoppuhr neu starten
            calibrationStart = std::chrono::steady_clock::now();
            
            touchDetector.clearReference();
            manualCalibrationMode = ! arucoAvailable;


            if (keyStateManager != nullptr)
            {
                delete keyStateManager;
                keyStateManager = nullptr;
            }


            latestRectifiedDepth.release();


            destroyWindow(
                rectifiedWindow
            );


            cout << endl;

            cout
                << "Kalibrierung zurückgesetzt."
                << endl;

            cout
                << "Erneut auf "
                << "die 4 Ecken der Matte klicken."
                << endl;
        }


        // ====================================================
        // C = TIEFENREFERENZ AUFNEHMEN
        // ====================================================

        if (
            c == 'c'
            ||
            c == 'C'
        )
        {
            if (
                calibration.isCalibrated()
                &&
                !latestRectifiedDepth.empty()
            )
            {
                touchDetector.setReferenceDepth(
                    latestRectifiedDepth
                );


                cout << endl;

                cout
                    << "===================================="
                    << endl;

                cout
                    << "TIEFENREFERENZ GESPEICHERT"
                    << endl;

                cout
                    << "Die Matte darf nicht verschoben werden."
                    << endl;

                cout
                    << "Jetzt kann "
                    << "ein Fuß auf eine Taste gestellt werden."
                    << endl;

                cout
                    << "===================================="
                    << endl;

                cout << endl;
            }
            else
            {
                cout
                    << "Aufnahme fehlgeschlagen: "
                    << "Tiefenreferenz."
                    << endl;

                cout
                    << "Zuerst die Kalibrierung "
                    << "der 4 Ecken durchführen."
                    << endl;
            }
        }


        // ====================================================
        // Kurze Pause
        // ====================================================

        usleep(
            5000
        );
    }


    // ========================================================
    // 9. AUFRÄUMEN
    // ========================================================

    if (colorAvailable)
    {
        colorStream.stop();
        colorStream.destroy();
    }


    depthStream.stop();
    depthStream.destroy();


    device.close();


    OpenNI::shutdown();


    destroyAllWindows();


    if (keyStateManager != nullptr)
    {
        delete keyStateManager;
        keyStateManager = nullptr;
    }


    return 0;
}
