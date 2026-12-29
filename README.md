# PackMakerLite im Windows-11-Kontextmenü

Die Lösung ist ein separates lokales Entwicklerwerkzeug für Windows 11 x64.

## Erstellen und installieren

1. Visual Studio 2022 mit „Desktopentwicklung mit C++“, MSVC v143 und Windows 11 SDK verwenden.
2. `PMLShellExtension.sln` öffnen und die gesamte Projektmappe in **Release | x64** erstellen.
   In `bin\x64\Release` werden `PMLShellExtension.dll` und `PMLRunner.exe` erwartet.
3. Das vorhandene `%SystemRoot%\System32\PackMakerLite.exe` muss installiert sein.
4. Eine **Windows PowerShell 5.1 (x64) als Administrator** mit demselben Benutzerkonto
   öffnen, das den Explorer verwendet. Nur eigene, vertrauenswürdige Builddateien installieren.

```powershell
.\Install.ps1
```

Für Debug-Builds gibt es `-Configuration Debug`. Das Skript erstellt mit MakeAppx
ein temporäres MSIX mit Paketlogos aus dem Programmsymbol. Es installiert das Paket
über `Add-AppxPackage -AllowUnsigned` für das aktuelle Konto. Windows verlangt für
unsignierte Pakete mit ausführbarem Inhalt erhöhte Rechte. Das Verfahren ist für
[lokale Entwicklung](https://learn.microsoft.com/windows/msix/package/unsigned-package)
gedacht. Es installiert kein Zertifikat. Richtlinien auf verwalteten Geräten
können die Installation verhindern.

Nach Änderungen erneut bauen und installieren. Die Paketversion erhöht sich
automatisch. Bei gesperrten Dateien zuerst laufende Packvorgänge beenden und
gegebenenfalls ab- und wieder anmelden. Das Skript beendet den Explorer nicht.

## Verhalten

| Beispiel pro Eintrag | Menüpunkt | Aufruf im übergeordneten Ordner |
| --- | --- | --- |
| Ordner `locale.de` | PML Pack | `PackMakerLite.exe --nolog --parallel -p "locale.de"` |
| `locale.de.eix` oder `locale.de.epk` | PML Unpack | `PackMakerLite.exe --nolog --parallel -u "locale.de"` |

Windows bestimmt die genaue Position und Gruppierung im Menü.
Mit **Umschalt** oder **Strg** mehrere Ordner oder mehrere Packdateien markieren
und auf einen markierten Eintrag rechtsklicken. Bei einer Mischung aus Ordnern
und Dateien, anderen Dateitypen, Laufwerkswurzeln oder virtuellen Einträgen
bleibt der Befehl ausgeblendet.

Der Runner verarbeitet die Auswahl nacheinander in einem Konsolenfenster.
Er zeigt den Fortschritt als `[1/3]` mit dem jeweiligen Pfad an. Sind beide
Hälften eines Archivs markiert, entpackt er es nur einmal. Gleichnamige Archive
in verschiedenen Verzeichnissen bleiben getrennt. Nach einem Fehler laufen die
übrigen Aufträge weiter. Am Ende bleibt der erste Fehlercode sichtbar.
Die DLL implementiert IExplorerCommand im COM-Surrogat. Der Runner startet das
Programm direkt ohne cmd.exe. Wenn alle Aufträge erfolgreich waren, schließt sich das Konsolenfenster
automatisch. Bei Fehlern bleibt der Exitcode bis zum Tastendruck sichtbar.
Änderungen an den alten BAT-Dateien wirken nur auf die klassischen Einträge.
Für das Entpacken sollten beide Teile des Archivs im selben Ordner liegen.
PackMakerLite bestimmt, welche Ausgabedateien entstehen und ob es sie überschreibt.

## Entfernen

In Windows PowerShell 5.1 mit dem Benutzerkonto der Installation ausführen.

```powershell
.\Uninstall.ps1
```

Das Skript entfernt ausschließlich die lokale Paketregistrierung dieses Benutzers.
PackMakerLite, BAT-Dateien, Projektdateien und klassische Menüeinträge bleiben erhalten.
Falls das Menü noch den alten Zustand zeigt, einmal ab- und wieder anmelden.
