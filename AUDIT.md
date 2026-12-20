# Code-Audit phone-camera, 20.12.2026, Stand 0014714

## Urteil
Das Repo ist wartbar. Die Dateien sind klein und haben fast alle genau eine Aufgabe. Die heiklen Regeln (wann die Kamera läuft, wie das Bild gedreht wird, wann Androids Frage beantwortet ist) sind vom Gerät getrennt und getestet.

Zwei Schwächen tragen weiter. Den Ablauf „Kamera öffnen, loslassen, wiederholen“ gibt es nur als fertiges Ganzes, deshalb hat Klappe Companion ihn zweimal nachgebaut. Und die Android-Hälfte sagt bei einem Fehler nicht, woran es lag. Einen Vergleich gibt es nicht, es ist das erste Audit.

## Kennzahlen
| | letztes Audit | jetzt |
|---|---|---|
| Quelldateien | – | 31 (23 Bibliothek, 7 Tests, 1 Prüfwerkzeug) |
| Einträge in der Bestandsliste | – | 0 (keine Liste nötig, die Strukturprüfung meldet keinen Verstoß) |
| größte Datei (Zeilen) | – | 356 (`src/camera_stream.cpp`; ohne das übernommene Prüfwerkzeug mit 535) |
| längste Funktion (Zeilen) | – | 50 (`planes` in `src/android_camera.cpp`) |

## Funde

### 1. Die Arbeitsregeln und einige Kommentare beschreiben noch den Zustand vor dem Umzug
Behoben: #3

`agent.md` sagt, Companion baue eine eigene Kopie der Kamera und jede Korrektur müsse in beide Repos. Das stimmt nicht mehr: Companion bindet dieses Repo ein, und seine Kopie ist gelöscht. Wer der Regel folgt, sucht bei jeder Korrektur eine Stelle, die es nicht gibt. Vier Tests behaupten außerdem, sie liefen mit der „Desktop-App“; sie laufen mit dieser Bibliothek.

Vorschlag: die Sätze berichtigen. Die Änderung an `agent.md` musst du in Worten bestätigen.

Aufwand: klein. Risiko: keines, nur Text.

Beleg: `agent.md:9-10`; `tests/camera_hold_test.cpp:2`, `tests/camera_thread_test.cpp:2`, `tests/lent_picture_test.cpp:2`, `tests/question_turn_test.cpp:2`; Gegenprobe: `klappe-companion/.gitmodules:1-3`, `klappe-companion/app/CMakeLists.txt:46`.

### 2. Geht die Kamera nicht auf, steht nirgends, warum
Behoben: #5

Beim Öffnen und Auslösen gibt es rund ein Dutzend Schritte, an denen Android ablehnen kann. Alle enden in derselben Meldung „Kamera verloren“, ohne den Schritt und ohne Androids Fehlernummer. Das Protokoll schreibt danach sogar „opened“ (geöffnet), auch wenn es misslang. Die Desktop-Hälfte verwirft den Fehlertext von Qt ebenso. Das verteuert jede Fehlersuche auf einem fremden Telefon, und laut `REVIEW.md` ist das stumme Versagen hier der typische Fehler.

Vorschlag: an der Stelle, an der ein Schritt scheitert, eine Protokollzeile mit Schritt und Fehlernummer schreiben. Die Meldung an die App bleibt, wie sie ist.

Aufwand: klein. Risiko: gering, aber die betroffene Android-Datei hat keine Tests; einmal auf dem Telefon ansehen.

Beleg: `src/camera_stream.cpp:198-231`, `233-269`, `217-222`, `320-321`, `343`, `353`; `src/photo_camera_qt.cpp:50-55`.

### 3. Die Regeln für die Belichtung liegen hier, ihre Tests in Companion
Behoben: #6

Eine Datei enthält drei Bausteine für die Belichtung. Ihr Kommentar nennt einen Test, den es in diesem Repo nicht gibt; er liegt in Companion. Wer hier etwas daran ändert, sieht grüne Tests, obwohl nichts davon geprüft wurde. Der Fehler fiele erst auf, wenn Companion die neue Fassung übernimmt. Zwei der drei Bausteine (`AutomaticLight`, `Metering`) benutzt die Bibliothek selbst gar nicht, nur Companions Sucher.

Vorschlag: die beiden Sucher-Bausteine nach Companion verschieben; für den dritten (`SensorLight`) den vorhandenen Test hierher holen.

Aufwand: klein, je ein PR in beiden Repos. Risiko: gering, die Tests gibt es schon.

Beleg: `src/sensor_light.h:12`, `44-70`, `72-96`; `CMakeLists.txt:44-51`; Tests: `klappe-companion/app/tests/meter_flow_test.cpp:147-212`; Benutzer: `klappe-companion/app/platform/finder.h:129`, `finder_device_android.cpp:284`.

### 4. Den Ablauf um die Kamera gibt es dreimal, und die Kopien laufen auseinander
Behoben: #8

Die Bibliothek enthält die Regel, wann die Kamera laufen soll. Der Ablauf darum gehört fest zu `LiveCamera`: Erlaubnis abwarten, öffnen, späte Bilder einer alten Kamera verwerfen, nach einem Verlust neu starten. Wer eine eigene Aufnahmeart braucht, muss ihn nachbauen. Companion hat das für Sucher und Belichtungsmesser getan.

Ein Unterschied ist schon da: Verliert die App die Kamera, während sie nicht zu sehen ist, warten `LiveCamera` und Sucher still. Der Belichtungsmesser fragt die gemeinsame Regel nicht und meldet einen Fehler, der erst bei der Rückkehr von selbst verschwindet. Jede Korrektur an diesem Ablauf ist heute dreimal zu machen, in zwei Repos.

Vorschlag: den Ablauf aus `LiveCamera` in einen eigenen Baustein lösen, den alle drei benutzen.

Aufwand: groß (ein PR hier, danach je einer für Sucher und Belichtungsmesser). Risiko: mittel. `LiveCamera` und Sucher haben Tests mit einer nachgestellten Kamera, für den Ablauf des Belichtungsmessers fehlen sie und kämen zuerst.

Beleg: `src/live_camera.cpp:100-205`; `klappe-companion/app/platform/finder.cpp:97-108`, `170-184`, `238-256`, `266-280`; `klappe-companion/app/platform/fixed_camera.cpp:144-155`, `168-201`, `252-264`.

### 5. Das Umwandeln der Kamerabilder ist nicht getestet
Behoben: #7

Telefone legen die Farben eines Bildes auf drei Arten im Speicher ab. Der Code, der das erkennt und das Bild notfalls kopiert, enthält die längste Funktion des Repos; sie liegt genau an der erlaubten Grenze für Verzweigungen. Ein Fehler darin zeigt falsche Farben nur auf manchen Telefonen. Weil der Code in einer reinen Android-Datei steht, wird er bei der automatischen Prüfung nicht einmal übersetzt. Das gilt für gut 750 der rund 1.860 Zeilen der Bibliothek und ist in `agent.md` so festgehalten.

Vorschlag: das Erkennen der Ablage und das Kopieren, die selbst kein Android brauchen, in eine eigene Datei mit Tests legen, so wie es `lent_picture` schon vormacht.

Aufwand: mittel. Risiko: mittel, weil es heute keinen Test gibt; danach einmal auf dem Telefon ansehen.

Beleg: `src/android_camera.cpp:16-30`, `87-136`, `138-158`; `CMakeLists.txt:23-28`; `agent.md:23-24`.

### 6. Es ist nicht erkennbar, was Apps benutzen dürfen und was intern ist
Behoben: #9

`agent.md` nennt `LiveCamera` und `CameraStream` als das, worauf Apps bauen. Tatsächlich stehen den Apps alle 14 Schnittstellen-Dateien offen, und Companion bindet neun davon direkt ein. Wer eine scheinbar interne Datei ändert, kann eine App brechen, ohne dass etwas hier darauf hinweist.

Vorschlag: die von Apps benutzten Dateien in einen eigenen Ordner legen, nur diesen freigeben und `agent.md` angleichen. Am besten nach den Funden 3 und 4, denn dann sind es weniger.

Aufwand: mittel. Risiko: gering, ein Fehler zeigt sich beim Bauen der Apps.

Beleg: `CMakeLists.txt:20`; `agent.md:17-18`; Benutzung zum Beispiel `klappe-companion/app/platform/camera_device.cpp:5-8`, `finder.cpp:3-6`, `finder.h:3-6`, `capture.h:3`; `mitori-app/app/services/codescanner.cpp:8`.

### 7. Derselbe Zähler ist zweimal gebaut
Behoben: #4

Zwei Bausteine begrenzen, wie viele Bilder gleichzeitig unterwegs sind: einer für wartende, einer für verliehene Bilder. Beide rechnen Zeile für Zeile gleich und haben dieselbe Grenze von vier. Eine Korrektur am Zählen müsste zweimal gemacht werden, und sie schützt vor Schlimmem: Der eine Zähler verhindert, dass der Speicher vollläuft, der andere, dass die Kamera stehen bleibt.

Vorschlag: ein gemeinsamer Zähler, dem jede Stelle ihre eigene Grenze gibt. Die Grenzen bleiben getrennt, sie haben verschiedene Gründe.

Aufwand: klein. Risiko: gering, beide sind getestet.

Beleg: `src/camera_hold.h:52-71`, `src/lent_picture.h:22-39`; Tests `tests/camera_hold_test.cpp:71-82`, `tests/lent_picture_test.cpp:69-79`.

### 8. Die Fotogröße ist einstellbar, aber niemand stellt etwas anderes ein
Abgelehnt: 20.12.2026

Companion setzt genau den Wert, der ohnehin voreingestellt ist; Mitori setzt nichts. Dieselbe Zahl steht also in zwei Repos, und wer die Voreinstellung hier ändert, bewirkt in Companion nichts.

Vorschlag: in Companion die Zeile und die Zahl streichen und die Einstellung hier entfernen, bis eine App sie braucht. Dagegen spricht: Companion leitet seine Zahl aus der eigenen Höchstlänge seiner Fotos ab, die Voreinstellung hier heißt nur „3 Megapixel“. Die Werte sind gleich, die Gründe verschieden. Soll Companion seine Größe deshalb selbst festlegen, lehne den Fund ab.

Aufwand: klein, je ein PR in beiden Repos, Companion zuerst. Risiko: gering; ein Test prüft die Einstellung und wird angepasst.

Beleg: `src/live_camera.cpp:17`, `50-62`; `src/live_camera.h:35`, `57-59`, `72`; `klappe-companion/app/platform/capture.cpp:39`, `74`; `tests/live_camera_test.cpp:92-95`.

## Seit dem letzten Audit
Es ist das erste Audit dieses Repos; es gibt keine früheren Funde.
