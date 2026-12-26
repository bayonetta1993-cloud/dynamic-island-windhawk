# Windows-Release erstellen

## Schnellstart für den Herausgeber

1. Lade das Artefakt **unsigned-signing-kit** ausschließlich aus einem erfolgreichen, überprüften Build auf dem eigenen Branch **main** herunter. Verwende nie ein Paket aus einem fremden Pull Request. Die mitgelieferten Prüfsummen erkennen beschädigte Dateien, bestätigen aber keine Herkunft.
2. Entpacke das gesamte Archiv auf deinem dauerhaften Windows-11-PC. Starte **Release.cmd** im Ordner neben **unsigned**. Die Skriptrichtlinie muss das geprüfte Skript zulassen. Visual Studio wird für diesen Weg nicht benötigt.
3. Fehlt SignTool, bietet der Assistent den Download der Microsoft SDK BuildTools über NuGet an. Prüfsumme und Microsoft-Signatur werden kontrolliert. Bestätige die Fragen nach Prüfung mit **JA**. Der Schlüssel bleibt im persönlichen Windows-Zertifikatsspeicher. Notiere den angezeigten Fingerabdruck unabhängig vom GitHub-Konto.
4. Im sich öffnenden Ordner liegen die vier Release-Dateien. Folge den Test- und Veröffentlichungsschritten 4 und 5 unten.

## Alternativer lokaler Build aus dem Quellcode

Nur für den Herausgeber. Für die Veröffentlichung muss ein vertrauenswürdiger Windows-PC mit Visual Studio und UWP-C#-Tools, .NET Native, Windows SDK 10.0.22621.0 und SignTool bereitstehen. Die CI erstellt nur ein unsigniertes Testpaket. Der lokale Build kompiliert erneut aus dem geprüften Quellstand.

1. Prüfe den Quellstand. Änderungen am Assistenten mit Python 3 und `python setup/embed.py` einbetten. Bei einer neuen Version auch Release-URL, Manifestversion, Mod-Version und Mindestversion aktualisieren.
2. Starte [Release.cmd](Release.cmd) im Projektordner mit einem normalen Windows-Konto. Die lokale Skriptrichtlinie muss das geprüfte Skript zulassen. Der Build erstellt die x64-App und sammelt Laufzeitpakete. Bestätige das Anlegen des nicht exportierbaren Schlüssels nur auf deinem dauerhaften Signaturrechner. Der private Schlüssel verbleibt im persönlichen Zertifikatsspeicher. Vergleiche bei Folgeversionen den SHA-256-Fingerabdruck mit deinem bisherigen Wert.
3. Der Ausgabeordner enthält IslandBridge.zip mit MSIX, öffentlichem Zertifikat und Laufzeitabhängigkeiten, die angepasste Mod-Datei, IslandBridge.cer und SHA256SUMS.txt. Nur diese vier Dateien sind für das Release vorgesehen. Die Option /sha1 von SignTool wählt das Zertifikat im Speicher aus. Die Paketsignatur verwendet SHA-256.
4. Teste auf einem separaten Windows-11-x64-System ohne Entwicklermodus die lokal ausgewählte ZIP, die UAC-Abfrage, den Benachrichtigungszugriff und die Deinstallation. Ablehnen muss vor Änderungen abbrechen. Veränderte ZIP-Dateien müssen bereits vor UAC scheitern. Eine alte, per Entwicklermodus registrierte Bridge bei Paketkonflikten zuerst über Windows deinstallieren. Dabei gehen lokale App-Daten verloren.
5. Lege unter bayonetta1993-cloud/dynamic-island-windhawk einen GitHub-Release mit Tag v0.8.0 für den geprüften Commit an. Lade die vier Dateien gemeinsam hoch, veröffentliche den SHA-256-Fingerabdruck zusätzlich über einen unabhängigen Kanal und teste den Online-Download. Beim Ersetzen eines Pakets ist eine neue Mod-Version mit aktualisierten Prüfsummen nötig.

## Schlüsselwechsel

Das Zertifikat gilt zwei Jahre. Es gibt keinen externen Zeitstempel. Plane frühzeitig eine neue Signierung. Bei Verlust oder Verdacht auf Missbrauch die Verteilung stoppen, Nutzer über den alten Fingerabdruck informieren und das alte Zertifikat auf betroffenen Rechnern entfernen lassen. Eine selbstsignierte Identität hat keinen zentralen Widerruf. Beim Wechsel das neue Zertifikat gesondert bestätigen. Alte Zertifikate anhand ihres Fingerabdrucks über die alte Mod-Version oder die Computerzertifikatsverwaltung entfernen. Niemals Schlüsseldateien ins Repository oder nach GitHub Actions kopieren.
