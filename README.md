# Dynamic Island 0.8.0 für Windhawk auf Windows 11 Pro

**[Windhawk-Mod herunterladen](https://github.com/bayonetta1993-cloud/dynamic-island-windhawk/releases/download/v0.8.0/dynamic-island-overlay.wh.cpp)** · [Alle Dateien und Prüfsummen](https://github.com/bayonetta1993-cloud/dynamic-island-windhawk/releases/tag/v0.8.0) · [Datenschutz](PRIVACY.md)

## Schnellstart

1. Installiere [Windhawk](https://windhawk.net/) und wähle **Create a New Mod**.
2. Öffne die heruntergeladene `.wh.cpp`-Datei im Texteditor. Kopiere den gesamten Inhalt in den Mod-Editor, klicke **Compile Mod** und aktiviere den Mod.
3. Bewege die Maus oben in die Bildschirmmitte. Mit dem Mausrad wechselst du zwischen den Widgets.

**Windows-Benachrichtigungen sind optional.** Für alle anderen Widgets reicht die Mod-Datei. Aktiviere für Hinweise den **Benachrichtigungszugriff** in den Mod-Einstellungen. Der Assistent lädt die [Island Bridge 1.3](https://github.com/bayonetta1993-cloud/dynamic-island-windhawk/releases/download/v0.8.0/IslandBridge.zip) herunter. Bei einem Update zuerst **Aus** speichern und erneut aktivieren.

> Die Bridge ist selbstsigniert. Das Zertifikat gilt für alle Konten auf dem PC und kann auch andere mit diesem Schlüssel signierte Pakete vertrauenswürdig machen. Prüfe vor der Freigabe den SHA-256-Fingerabdruck über eine unabhängige Quelle. Die vollständige Installation auf einem frischen Windows-PC ist noch nicht bestätigt.

    C908F45456B4077069076FFA5CD192F965AB65DFA264B837EAA1D9DA75DB27F2

## Bedienung

- Bewege die Maus oben mittig in die unsichtbare Zone von 460 × 24 DIP. Die Island erscheint nach etwa 80 ms und öffnet sich anschließend. Die Randzone fängt keine Klicks ab. Passe `triggerWidth`, `triggerHeight`, `hoverMs`, `tolerance` und `hideDelay` in Windhawk an. Die Standardtoleranz beträgt 24 DIP, die Schließverzögerung 450 ms. Diese Zone ersetzt den früheren Wert `edgePixels`.
- Drehe das Mausrad über der Island. Über einem Audiokanal ändert das Rad dessen Pegel. Auf den übrigen Flächen wechselt jede Rastung die Seite. Bei schnellem Scrollen merkt sich die Island das letzte Ziel. Die Auswahl bleibt während der Bedienung erhalten.
- Automatisch haben Hinweise Vorrang vor Downloads, laufender Musik und der Startseite. Ein passender Toast bleibt aktiv, solange die Bridge ihn im Benachrichtigungscenter findet. Bei mehreren Downloads verfolgt die Anzeige einen Auftrag. Nach einem erkannten Abschluss bleibt das Ergebnis standardmäßig vier Sekunden sichtbar (`dwellMs`).
- `showMusic` hält die kompakte Island bei laufender Musik sichtbar. Schalte diese Option aus, wenn die Island auch bei Musik im Leerlauf verschwinden soll. Die Musikkarte erscheint dann beim nächsten Aufruf. Der Equalizer reagiert auf den Wiedergabestatus und ist dekorativ. Bei verfügbaren SMTC-Zeitdaten erscheint eine Positionsleiste.
- Ohne aktive Meldung, Download oder sichtbare Musik gleitet die Island nach oben aus dem Bild. Eine Berührung der Randzone öffnet sie wieder. Für die Startseite kannst du jederzeit **Start** anklicken.

## Zwischenablage

Ziehe Text, Bilder oder Dateien auf den Tab **Zwischenablage** oder in seine offene Fläche. Bis zu sechs kompakte Einträge sind gleichzeitig sichtbar. Die Pfeile am rechten Rand blättern weiter. Die neuesten Einträge stehen oben. Ein Mehrfach-Drop aus dem Explorer legt für jede Datei einen eigenen Eintrag an.

- Klicke einen abgelegten Eintrag an, um ihn in die Windows-Zwischenablage zu kopieren. Mit Strg+V fügst du ihn in der Ziel-App ein. **×** entfernt ihn aus der Island. Bei Dateien speichert die Island den Pfad. Verschobene und gelöschte Dateien lassen sich darüber nicht mehr einfügen.
- Ein separater Eintrag **Aktuell** zeigt den Inhalt nach Kopieren oder Ausschneiden, wenn du den Tab öffnest. Die manuell abgelegten Elemente bleiben dabei erhalten. Der Mod erstellt keinen automatischen Verlauf deiner Kopiervorgänge.
- Die Ablage hält bis zu 18 manuelle Einträge und insgesamt 64 MiB an Nutzdaten im Arbeitsspeicher. Bei voller Ablage entfallen die ältesten Einträge. Beim Entladen des Mods oder einem Explorer-Neustart endet die Sitzung. Der Mod speichert die Ablage weder auf der Festplatte noch im Netzwerk.
- Der Mod unterstützt Unicode-Text, Dateipfade über CF_HDROP und die Bildformate PNG, DIB und Bitmap. Für einen einzelnen Drop gelten 32 MiB, für PNG zusätzlich 16 MB. Virtuelle Dateien etwa aus Mail-Programmen können fehlen.

## Wetter

Wähle unter **Einstellungen → Wetter und Ortszeit** Berlin, Hamburg, München, Köln, Frankfurt am Main oder Wien. Der Standard ist Berlin. Die Windhawk-Einstellung `weatherLocation` ist ein String mit `$options`. Alte Koordinateneinträge aus Version 0.3 werden weiterhin gelesen. Mit **Wetter aus** schaltest du den Abruf ab und verwendest die Windows-Ortszeit.

Alle sechs Städte verwenden mitteleuropäische Zeit. Die Uhr und das Datum nutzen die Windows-Zeitzone „W. Europe Standard Time“ einschließlich der Sommerzeit. Auch für alte manuelle Koordinaten verwendet die Uhr diese Zeitzone. Der Mod übermittelt die gewählten Koordinaten per HTTPS an [Open-Meteo](https://open-meteo.com/). Für die kommerzielle Nutzung gelten die [Bedingungen des Anbieters](https://open-meteo.com/en/terms).

Ein eigener Thread lädt Temperatur, Wettercode und Tag/Nacht-Status. Windhawk speichert die letzte Antwort samt Koordinaten im lokalen Mod-Speicher. Bei gleichem Ort gilt der Cache 15 Minuten. Bei Fehlern folgen neue Versuche nach fünf Minuten. Der Mod zeigt bis zu 24 Stunden alte Werte mit Altersangabe.

Der Hintergrund der Startseite kombiniert den Tag/Nacht-Status des Wetterdiensts mit der Stunde am Zielort und dem Wettercode. Regen, Schnee, Sterne und ein Lichtschein bewegen sich nur in der geöffneten Ansicht. Der Wetterhintergrund aktualisiert sich in der offenen Startansicht etwa 16-mal pro Sekunde. Die übrigen Seiten haben eine dunkle Grundfläche mit langsam wanderndem, farbigem Licht, das sich mit der Tageszeit ändert. `weatherMotion` deaktiviert die Bewegung und erhält die Farben. Auch die Windows-Einstellung für reduzierte Bewegung wird berücksichtigt.

## 1. Architektur und Stack

**C++23, Win32, Direct2D und GDI+ für den Mod.** Windhawk kompiliert nativen C++-Quellcode und lädt die DLL hier in den Windows-Explorer. Win32 bietet direkten Zugriff auf die Fensterstile für ein Topmost-Fenster ohne Aktivierung. Direct2D zeichnet die halbtransparente Glasfläche mit Verlauf und Randlicht. Bei einem Fehler übernimmt GDI+ die Fläche. `backdropBlur` fordert über die undokumentierte Windows-Funktion `SetWindowCompositionAttribute` den Modus `ACCENT_ENABLE_BLURBEHIND` an. Windows bestimmt die Stärke. Je nach Windows-Build, Layered-Window-Unterstützung und Systemeinstellungen kann der Effekt fehlen. Bei Darstellungsproblemen lässt sich die Option ausschalten. Der dunkle Verlauf hat oben 94 %, in der Mitte 96,5 % und unten 98 % Deckkraft. Hinzu kommen 18 DIP Randlicht und 12 DIP Innenschatten. GDI+ zeichnet Schrift und Bilder in einen wiederverwendeten ARGB-Puffer. C++/WinRT liefert die typisierten SMTC-Schnittstellen. C# kommt in der getrennten UWP-Benachrichtigungs-Bridge zum Einsatz, die Windows eine Paketidentität für den Zustimmungsdialog zur Verfügung stellt.

- Der Fensterthread verarbeitet Eingaben, zeichnet und animiert. Ein Worker liest die Datenquellen und übergibt einen Snapshot über `WM_APP`. Bedienaktionen laufen als kleine Befehle in Gegenrichtung.
- `WS_EX_NOACTIVATE`, `SW_SHOWNOACTIVATE` und `MA_NOACTIVATE` halten den Fokus bei der aktuellen Anwendung. `WS_EX_TOOLWINDOW` hält die Island aus Alt+Tab heraus. Die vollständig transparenten Ecken des Layered Window lassen Zeigerereignisse durch. Die sichtbare Fläche nimmt Eingaben für Hover und Bedienelemente an.
- Die kompakte Ansicht fährt in 120 ms ein. Nach 80 ms Pause vergrößert sie sich in 280 ms mit leichtem Überschwingen. Beim Schließen verblasst der Inhalt, die Ansicht schrumpft in 200 ms und gleitet nach 60 ms Pause in 210 ms nach oben. Ein Seitenwechsel dauert 220 ms. Die tatsächlichen Zeiten hängen vom Windows-Timer ab. Ist die Windows-Option für Clientanimationen deaktiviert, erfolgen beide Übergänge sofort.
- Hinweise und Lautstärke werden etwa alle 500 ms, Medien, Systemwerte und Downloads etwa jede Sekunde abgefragt. Der GPU-Temperaturwert wird alle fünf Sekunden aktualisiert. Der Worker meldet Änderungen. Im Ruhezustand zeichnet das Fenster bei neuen Daten. Die tatsächlichen Intervalle können sich durch verzögerte Antworten einzelner Windows-Dienste verlängern.

## 2. Mod installieren und ausprobieren

1. Installiere [Windhawk](https://windhawk.net/) auf Windows 10 ab Version 1809 oder Windows 11. Die SMTC-Sitzungs-API benötigt mindestens Windows 10 1809. Der Quellcode wurde für x64 quergelinkt. Windhawk kompiliert die DLL vor Ort.
2. Erstelle in Windhawk über **Create a New Mod** einen lokalen Mod. Ersetze den gesamten Vorlagenquelltext durch [dynamic-island-overlay.wh.cpp](https://github.com/bayonetta1993-cloud/dynamic-island-windhawk/releases/download/v0.8.0/dynamic-island-overlay.wh.cpp). Klicke **Compile Mod** und aktiviere den Mod. Der Windhawk-Compiler liefert die C++/WinRT-Header und übernimmt die Bibliotheken aus `@compilerOptions`.
3. Berühre den oberen Bildschirmrand und prüfe, ob die Pillenform oberhalb des aktiven Fensters erscheint. Öffne sie per Hover oder Klick. Wechsle die Karte per Tab-Leiste, horizontaler Wischgeste oder Ziehen, horizontalem oder normalem Mausrad. **Strg + Alt + ←/→** gilt optional, solange die Island geöffnet ist. Mit **×** oder Rechtsklick schließt sie. Bei einer laufenden Aktivität bleibt die kompakte Ansicht sichtbar.
4. Passe unter **Settings** den Monitor, die Offsets und die Animationsdauer an. Bei `primary` gilt der Primärmonitor. `cursor` verwendet den Monitor unter dem Mauszeiger beim Anwenden der Einstellungen. `offsetX` und `offsetY` werden in DIP auf die Arbeitsfläche angewendet. Der horizontale Ausgangspunkt ist die Mitte. Mit `autoExpand` steuerst du das ereignisgesteuerte Aufklappen.

Der Kopf der `.wh.cpp` enthält die Mod-ID, den Namen, die Version, `@include explorer.exe` und die Linkeroptionen. Der Block `WindhawkModSettings` definiert Standardwerte und Auswahlfelder. `Wh_ModInit` lädt die Einstellungen und stellt eine Instanz pro Windows-Sitzung sicher. `Wh_ModAfterInit` startet den Fensterthread. `Wh_ModSettingsChanged` übergibt neue Einstellungen. `Wh_ModUninit` signalisiert den Threads das Ende und wartet, bevor Windhawk die DLL entlädt. Die Implementierung kommt ohne API-Umleitungen über `Wh_SetFunctionHook` aus.

## 3. Module

### Benachrichtigungen

Der Mod zeigt den neuesten passenden Toast mit Appname, Titel, Kurztext und App-Symbol an. **Verwerfen** entfernt den Toast über `UserNotificationListener.RemoveNotification` aus dem Windows-Benachrichtigungscenter. Danach rückt der nächste passende Eintrag nach. **Öffnen** startet, soweit Windows sie über ihre AppUserModelID auflösen kann, die sendende App. Einen allgemeinen Deep Link zur Originalaktion des Toasts liefert der Listener nicht.

### Einrichtung ohne Kommandozeile

Verwende die oben verlinkte Release-Datei. Im Entwicklungsquellcode stehen Platzhalter für die Prüfsummen. Die restlichen Widgets funktionieren ohne Bridge. Siehe [Windows-Release erstellen](SIGNING.md) und [Datenschutz](PRIVACY.md).

1. Kopiere die Mod-Datei aus dem Release in Windhawk und kompiliere sie. Wähle **Benachrichtigungszugriff → Aktivieren und Windows-Freigabe anfragen** und speichere. Zum Wiederholen zuerst **Aus** speichern.
2. Wähle den GitHub-Download oder die zum Release gehörende lokale IslandBridge.zip. Der Assistent vergleicht die SHA-256-Prüfsumme mit der Mod-Datei.
3. Prüfe den Fingerabdruck anhand einer unabhängigen Quelle. Das selbstsignierte Zertifikat bestätigt keine extern geprüfte Herausgeberidentität. Es gilt für den gesamten Computer und kann auch andere mit diesem Schlüssel signierte Pakete vertrauenswürdig machen. Nur bei Vertrauen zustimmen. Nur die Änderung des Speichers „Vertrauenswürdige Personen“ benötigt Administratorrechte.
4. Nach erfolgreicher Signaturprüfung installiert Windows das Paket für dein Konto und fragt separat nach dem Benachrichtigungszugriff. Eine bereits registrierte Bridge ab 1.3 wird wiederverwendet. Der Assistent nutzt intern Windows PowerShell. Endnutzer brauchen weder Visual Studio noch den Entwicklermodus.
5. **Bridge und Zertifikat entfernen** bietet das Entfernen der App und des Zertifikats getrennt an. Bei mehreren Windows-Konten vorher prüfen, ob andere Nutzer das Zertifikat noch benötigen. Anschließend auf **Aus** stellen.

**Aus** ist der Standard und beendet das Einlesen im Mod. Eine bereits laufende Bridge kann weiterhin lokal Daten bereitstellen. Für den Entzug der Windows-Berechtigung wähle **Windows-Datenschutz öffnen** und ändere die Freigabe in Windows. Zum erneuten Anzeigen wähle wieder **Aktivieren**. Für die automatische Erkennung lasse `notificationBridgePfn` leer. Das Paket wird innerhalb von 15 Sekunden erkannt. Windows kann eine minimierte UWP-App suspendieren. Nach 15 Sekunden ohne Aktualisierung blendet die Island veraltete Hinweise aus.

Trage unter `notificationApps` optional Appnamen oder AppUserModelIDs ein, mit Semikolons getrennt. Ein leerer Filter zeigt Toasts aller Apps an. Ein neuer passender Toast einer erlaubten App kann die Island automatisch öffnen.

Die optionale C#-Bridge ist ausschließlich für Windows-Toasts zuständig. `startNotificationBridge` versucht beim Laden des Mods einmal, eine erkannte, zuvor eingerichtete Bridge über ihre AppUserModelID zu öffnen, wenn ihr letzter Datenstand älter als 15 Sekunden ist. Das kann das Fenster der Bridge in den Vordergrund holen. Die erste Bereitstellung dieses UWP-Pakets und die Freigabe über Windows sind separat erforderlich.

Die Bridge reagiert auf Änderungsereignisse und gleicht spätestens alle fünf Sekunden ab, solange sie läuft. Sie schreibt bis zu 30 Toasts und kleine App-Logos in ihr lokales Paketverzeichnis. Der Mod liest die Daten von dort und übergibt Verwerfungsbefehle als leere Dateien mit numerischer Toast-ID. Die Bridge liest die Daten im Windows-Benutzerkontext und überträgt sie nicht über das Netzwerk. Vorschauen liegen im lokalen Paketverzeichnis, bis ein neuer Snapshot sie ersetzt. Der App-Filter gilt für die Anzeige im Mod.

[Microsoft-Dokumentation zu UserNotificationListener](https://learn.microsoft.com/windows/apps/develop/notifications/app-notifications/notification-listener)

### Medien

`MediaModule` nutzt `GlobalSystemMediaTransportControlsSessionManager.GetCurrentSession`. Die Kartenansicht zeigt Titel, Interpret, Albumcover und die Schaltflächen für Wiedergabe/Pause, zurück und weiter. Starte zum Testen Spotify oder spiele ein YouTube-Video in einem Browser ab, der die Sitzung an Windows meldet. Bei mehreren Playern gilt die Sitzungswahl von Windows. Ob Albumcover, Interpret und Titelsprung verfügbar sind, hängt von der jeweiligen Sitzung ab. Browser können die Hardware-Mediensteuerung konfigurieren. Die Schaltflächen können nur Aktionen auslösen, die die Sitzung akzeptiert.

[Microsoft-Dokumentation zu SMTC-Sitzungen](https://learn.microsoft.com/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager)

### Audio

**Gesamt** regelt das Windows-Standardgerät für Wiedergabe. **Mikrofon** steuert das Standardgerät für Aufnahme. Der Mod sucht bei sichtbarem Mixer zusätzlich nach aktiven Core-Audio-Sitzungen auf den angeschlossenen Wiedergabe- und Aufnahmegeräten. Blaue Punkte und OUT stehen für Wiedergabe, rosa Punkte und MIC für Aufnahme. Eine App kann mehrere Sitzungen haben. Windows kann eine Sitzung auch während einer kurzen Tonpause aktiv halten.

Klicke oder ziehe auf der jeweiligen Leiste. Das Mausrad über der Kachel regelt den Pegel um zwei Prozentpunkte pro Rastung. Ab sieben Kanälen blättere mit den Pfeilen rechts. Die Steuerung verwendet `IAudioEndpointVolume` und `ISimpleAudioVolume`. Stummschaltung bleibt erhalten. Bei exklusiven Streams, geschützten Prozessen und einigen Aufnahmetreibern kann Windows einzelne Sitzungen verbergen oder Pegel koppeln. Der Mixer liest Sitzungsdaten und Lautstärken, keine Audiosignale.

[Microsoft-Dokumentation zu IAudioEndpointVolume](https://learn.microsoft.com/windows/win32/api/endpointvolume/nn-endpointvolume-iaudioendpointvolume)

### Systemleistung

Die Systemdaten-Bridge `SystemBridge` ist in der Windhawk-Datei enthalten. Windhawk kompiliert sie zusammen mit dem Overlay. Der Fensterthread startet sie beim Laden und wartet beim Entladen auf ihr Ende. Es ist keine weitere Installation für die Leistungsanzeige erforderlich. Die Bridge wartet auf ein Windows-Ereignis, solange die Systemkarte geschlossen ist. Nach dem Öffnen benötigen CPU, GPU und Netzwerk für die Differenzmessung bis zu zwei Abtastungen.

CPU, RAM, GPU und Netzwerk stehen nebeneinander in vier farblich markierten Spalten mit einheitlichen Überschriften. Die GPU-Karte zeigt den gekürzten Adapternamen, Auslastung, Temperatur und dedizierten Videospeicher in GiB. DXGI wählt die Hardware-GPU mit dem größten dedizierten Speicher aus. Die Adapter-ID verbindet die PDH-Zähler für die am stärksten ausgelastete Engine und die Speicherbelegung mit demselben Gerät. Der Temperaturwert stammt aus der WDDM-Treiberschnittstelle. Bei genau einer erkannten NVIDIA-GPU dient NVML als Ersatzquelle. Fehlen Treiberdaten, bleibt der Wert als Gedankenstrich sichtbar. Auf integrierten GPUs mit gemeinsamem Speicher ist die dedizierte Speicherkapazität oft sehr klein oder unbekannt.

Die CPU-Auslastung kommt aus PDH, die RAM-Belegung aus `GlobalMemoryStatusEx`. Die Netzwerkkurve enthält 40 Messungen der Summe von Empfang und Versand. Die Pfeile zeigen beide Raten einzeln in MiB/s. `GetIfTable2` liefert die Bytezähler aktiver Hardwareschnittstellen. Virtuelle Adapter und manche virtuelle Maschinen können dadurch ohne Messwerte bleiben.

### Downloads

`DownloadModule` sucht im konfigurierten lokalen Ordner nach kürzlich geänderten `.crdownload`- und `.part`-Dateien. Für die neueste passende Datei zeigt die Karte die bisherige Dateigröße mit einem Fortschrittsindikator ohne Prozentwert. Andernfalls sucht das Modul nach aktiven BITS-Downloads des aktuellen Benutzers und zeigt den Fortschritt in Prozent, wenn BITS die Gesamtgröße kennt. Setze `downloadFolder`, wenn dein Browser einen anderen Ordner verwendet.

Windows bietet keinen gemeinsamen Fortschrittsfeed für beliebige Browser und Downloadmanager. Je nach Browser, Safe-Browsing-Prüfung, Zielordner und Dateiendung kann die Dateierkennung ausbleiben. Pausierte Downloads können noch kurz als aktiv erscheinen. Für exakte Browser-Prozente kann eine Browser-Erweiterung mit der offiziellen `downloads`-API `bytesReceived` und `totalBytes` an einen Native-Messaging-Host melden. Für andere Downloadmanager eignet sich deren jeweilige API.

[Microsoft-Dokumentation zu BITS](https://learn.microsoft.com/windows/win32/bits/background-intelligent-transfer-service-portal) · [Chrome Downloads API](https://developer.chrome.com/docs/extensions/reference/api/downloads)

## 4. Windows-Abnahme

- Kopiere Text und ein Bildschirmfoto, schneide eine Datei aus und prüfe jeweils den geöffneten Zwischenablage-Tab. Ziehe mehrere Dateien auf den Tab, prüfe die Dateinamen und vergewissere dich, dass die Dateien am ursprünglichen Ort liegen. Leere die Windows-Zwischenablage und prüfe, ob die manuell abgelegten Dateien erhalten bleiben. Kopiere eine davon per Klick zurück und teste das Einfügen in einen anderen Ordner.
- Starte gleichzeitig Musik und eine Sprachaufnahme. Prüfe getrennte Regler und Mausradsteuerung sowie den Wechsel des Standardgeräts.
- Prüfe die Modi Aus, Aktivieren und Windows-Datenschutz bei laufendem Mod. Die Hinweiskarte sollte nur bei einem Toast Inhalte und dessen Aktionen zeigen.
- Teste die Unschärfe ein- und ausgeschaltet bei hellem und dunklem Desktop.

- Öffne Editor oder Terminal und tippe während des Überfahrens der Island weiter. Prüfe anschließend die transparenten Ecken und die Topmost-Darstellung auf verschiedenen Monitoren. Exklusive Vollbildanwendungen und der sichere UAC-Desktop liegen außerhalb der Reichweite dieses Fensters.
- Prüfe horizontale Gesten auf dem Zielgerät. Touchscreens können `WM_GESTURE` liefern. Präzisionstouchpads hängen von den Windows-Einstellungen und der Zuordnung zu horizontalem Scrollen ab. Aktiviere bei Bedarf unter Windows in den Mauseinstellungen das Scrollen in inaktiven Fenstern. Die registrierten Pfeiltastenkürzel können durch eine andere Anwendung belegt sein.
- Teste die sieben Karten mit Spotify, YouTube, einem Wechsel des Audiogeräts, einem Browser-Download, einem Wetterort und einem Toast. Überprüfe auch das Verhalten bei widerrufener Benachrichtigungsfreigabe.
- Deaktiviere und aktiviere den Mod erneut. Prüfe, ob Fenster und Tastenkürzel verschwinden und danach genau eine Island erscheint. Der Mod wartet beim Entladen auf laufende COM-Aufrufe, damit kein Thread im entladenen DLL-Code weiterläuft.
- Die Schaltflächen werden im Moment gezeichnet und per Trefferprüfung bedient. Für eine Veröffentlichung mit vollständiger Tastatur- und Screenreader-Bedienung fehlen UI-Automation-Peers.
