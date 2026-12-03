# Versuchsprotokoll T1–T6 – Bodenklavier

## A.1 Zielsetzung und Versuchsaufbau

Die Versuchsreihe dient der funktionalen und experimentellen Evaluation des kamerabasierten Bodenklaviers. Verglichen werden die tiefenbildbasierte Erkennung mittels Orbbec Astra und die farbbildbasierte Erkennung mittels RGB-Kamera. Als gemeinsame Hardwareplattform dient ein Raspberry Pi 5. Die Klaviermatte (255 × 80 cm) umfasst 14 weiße und 10 schwarze Tasten. Vier ArUco-Marker ermöglichen die automatische geometrische Kalibrierung.

**Dokumentationsstatus:** Nachträgliche Zusammenfassung der zuvor dokumentierten Ergebnisse; kein originales, zeitgestempeltes Messprotokoll. Rohdaten und Versuchsbedingungen sind vor der endgültigen Übernahme in die Bachelorarbeit zu überprüfen. Fehlende Messwerte werden nicht ergänzt.

## A.2 T1 – Erkennungsgenauigkeit

**Ziel:** Korrekte Zuordnung einzelner Tastenaktivierungen.

**Durchführung:** System initialisieren, Matte kalibrieren, leere Matte als Referenz erfassen, jede der 24 Tasten fünfmal aktivieren und erwartete mit erkannter Taste vergleichen.

| Messgröße | Tiefenkamera | RGB-Kamera |
|---|---:|---:|
| Versuche | 120 | 120 |
| Weiße Tasten korrekt | 70/70 | 70/70 |
| Schwarze Tasten korrekt | 50/50 | 4/50 |
| Korrekte Erkennungen | 120 | 74 |
| Nicht korrekte Erkennungen | 0 | 46 |
| Erkennungsrate | 100 % | 61,67 % |

**Beobachtung:** Die RGB-Variante weist insbesondere bei schwarzen Tasten Schwierigkeiten auf.

**Einschränkung:** Eine korrekte Tastenzuordnung ist kein eindeutiger Nachweis eines physischen Bodenkontakts. Die Einzelzuordnung der vier erfolgreichen schwarzen RGB-Tastenaktivierungen ist anhand der Rohdaten zu prüfen.

## A.3 T2 – Systemstabilität und Fehlauslösungen

**Ziel:** Untersuchung unbeabsichtigter Aktivierungen bei unbenutzter Matte.

**Durchführung:** Nach Initialisierung, Kalibrierung und Referenzaufnahme wird die leere Matte fünf Minuten beobachtet. Bei RGB ist die Schattenfilterung aktiviert.

| Messgröße | Tiefenkamera | RGB-Kamera |
|---|---:|---:|
| Beobachtungsdauer | 300 s | 300 s |
| Fehlauslösungen | 0 | 0 |
| Fehlauslösungen pro Minute | 0 | 0 |

**Beobachtung:** Keine unbeabsichtigten Aktivierungen im Beobachtungszeitraum.

**Einschränkung:** Keine Aussage über allgemeine Fehlerfreiheit oder andere Umgebungsbedingungen.

## A.4 T3 – Automatische ArUco-Kalibrierung

**Ziel:** Untersuchung der Zuverlässigkeit und Dauer der automatischen geometrischen Kalibrierung.

**Durchführung:** Kamera positionieren, System starten, vier Marker automatisch erkennen lassen, geometrische Transformation berechnen und entzerrte Matte überprüfen. Vorgang wiederholen.

### Tiefenkamera

| Messgröße | Ergebnis |
|---|---:|
| Dokumentierte Kalibrierungsvorgänge | 14 |
| Mittlere Kalibrierungsdauer | 1,74 s |
| Erforderliche gültige Bilder | 30 |
| Gültige Bilder unter günstigen Bedingungen | 30/30 |

### RGB-Kamera

| Messgröße | Ergebnis |
|---|---:|
| Versuche | 10 |
| Ohne Nachjustierung | 6 |
| Nach Nachjustierung | 4 |
| Endgültig fehlgeschlagen | 0 |
| Erfolgsrate ohne Nachjustierung | 60 % |
| Erfolgsrate einschließlich Nachjustierung | 100 % |

**Beobachtung:** Bei RGB war während der ersten vier Versuche eine Anpassung der Kameraposition erforderlich. Die folgenden sechs Kalibrierungen gelangen ohne weitere Anpassung.

**Einschränkung:** Die Bedingungen waren nicht vollständig identisch. Ein unmittelbarer quantitativer Vergleich ist eingeschränkt. Eine frühere, instabile Astra-Messreihe ist getrennt zu betrachten.

## A.5 T4 – Einfluss der Beleuchtungsbedingungen

**Ziel:** Untersuchung der Robustheit gegenüber unterschiedlichen Beleuchtungsbedingungen.

**Durchführung (RGB):** Je drei weiße und drei schwarze Tasten wurden pro Beleuchtungsbedingung fünfmal betätigt. Damit gingen je Bedingung 30 Versuche in die Auswertung ein.

| Beleuchtungsbedingung | Korrekt zugeordnete Betätigungen | Erkennungsrate |
|---|---:|---:|
| Natürliches Tageslicht (normal) | 15/30 | 50 % |
| Künstliches Raumlicht (hell, gleichmäßig) | 18/30 | 60 % |

**Ergänzende Beobachtungen nach Tastenfarbe:** Bei natürlichem Tageslicht waren weiße Tasten besser erkennbar als schwarze. Bei künstlichem Raumlicht durch Lampen wurden schwarze Tasten gut erkannt, während weiße Tasten beim Aufsetzen des Fußes schwer erkennbar waren. Diese Beobachtungen sind qualitativ. Die Erkennungsraten in der Tabelle beziehen sich jeweils auf alle 30 Versuche der betreffenden Beleuchtungsbedingung.

**Beobachtung:** Über die Beleuchtungsversuche hinweg war die RGB-Erkennung instabil. Zusätzliche unbeabsichtigte Aktivierungen wurden beobachtet, aber nicht quantitativ erfasst.

**Tiefenkamera:** Qualitativ untersucht. Eine vergleichbare quantitative Messreihe liegt für diesen Test nicht vor.

## A.6 T5 – Verarbeitungslatenz

**Ziel:** Messung der programminternen Verarbeitungsdauer bis zum Aufruf der Audiofunktion mittels `std::chrono::steady_clock`.

### Einzelmessungen RGB

| Messung | Latenz [ms] |
|---:|---:|
| 1 | 83,53 |
| 2 | 81,71 |
| 3 | 86,18 |
| 4 | 86,12 |
| 5 | 88,64 |
| 6 | 87,50 |
| 7 | 99,77 |
| 8 | 91,65 |
| 9 | 90,60 |
| 10 | 102,85 |
| 11 | 108,95 |
| 12 | 144,13 |
| 13 | 81,38 |

### Zusammenfassung

| Messgröße | Tiefenkamera | RGB-Kamera |
|---|---:|---:|
| Mittelwert | ca. 28,75 ms | 94,85 ms |
| Minimum | Nicht dokumentiert | 81,38 ms |
| Maximum | Nicht dokumentiert | 144,13 ms |
| Median | Nicht dokumentiert | 88,64 ms |

**Beobachtung:** Die dokumentierte mittlere Verarbeitungslatenz der RGB-Variante liegt über derjenigen der Tiefenkamera.

**Einschränkung:** Keine vollständige Kontakt-zu-Ton-Latenz. Kameraaufnahme und tatsächliche Audioausgabe werden nicht vollständig erfasst. Die Messgrenzen der beiden Implementierungen sind unterschiedlich und müssen beim Vergleich berücksichtigt werden.

## A.7 T6 – Mehrfacherkennung und Polyphonie

**Ziel:** Untersuchung der gleichzeitigen Erkennung und akustischen Wiedergabe mehrerer Tasten.

**Durchführung:** System initialisieren, kalibrieren und Referenz aufnehmen. Mehrere Tasten gleichzeitig aktivieren und Erkennung sowie Tonausgabe überprüfen.

| Szenario | Tiefenkamera | RGB-Kamera |
|---|---|---|
| Zwei Tasten gleichzeitig | Erfolgreich | Nicht erfolgreich |
| Drei Tasten gleichzeitig | Erfolgreich | Nicht dokumentiert |

**Beobachtung:** Die Tiefenvariante ermöglichte die gleichzeitige Erkennung und Wiedergabe von zwei beziehungsweise drei Tasten.

**Einschränkung:** Wiederholungszahlen fehlen; keine statistisch abgesicherte Erfolgsrate. Die genaue Ursache der RGB-Einschränkung wurde nicht abschließend untersucht.

## A.8 Zusammenfassung

| Test | Tiefenkamera | RGB-Kamera |
|---|---|---|
| T1 – Erkennungsgenauigkeit | 100 % | 61,67 % |
| T2 – Fehlauslösungen | 0 in 5 min | 0 in 5 min |
| T3 – Kalibrierung | Ø 1,74 s | 6/10 ohne Nachjustierung |
| T4 – Beleuchtung | Qualitativ untersucht | Tageslicht 15/30 (50 %), künstliches Raumlicht 18/30 (60 %) |
| T5 – Verarbeitungslatenz | Ø 28,75 ms | Ø 94,85 ms |
| T6 – Polyphonie | Zwei und drei Tasten | Zwei Tasten nicht erfolgreich |

Die Ergebnisse zeigen unter den untersuchten Bedingungen Vorteile der tiefenbildbasierten Variante. Aufgrund begrenzter Stichproben, teilweise unterschiedlicher Versuchsbedingungen und fehlender Einzelmessungen handelt es sich um eine Evaluation des entwickelten Prototyps, nicht um einen allgemeingültigen Vergleich der Kameratechnologien.

## A.9 Offene Prüfpunkte

- Originale Messprotokolle, Versuchsdaten und Softwareversionen zuordnen.
- Einzelmessungen der Tiefenkamera für T3 und T5 ergänzen, sofern vorhanden.
- Messgrenzen von T5 anhand der jeweiligen Implementierung dokumentieren.
- Fehlende Wiederholungszahlen und Beleuchtungsparameter nicht nachträglich erfinden.
