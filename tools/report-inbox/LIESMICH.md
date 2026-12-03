# Empfang für Fehlerberichte („Problem melden“)

Lumora Sync kann die Protokolle der PSP mit einem Klick anonym an dich schicken. Dafür braucht es
eine kleine Empfangsstelle im Netz. Dieser Ordner enthält sie als **Cloudflare Worker**: kostenlos,
ohne eigenen Server und ohne Kreditkarte.

| Datei | Zweck |
|---|---|
| `worker.js` | nimmt Berichte entgegen, prüft sie (nur erlaubte Textdateien, höchstens 2 MB, 5 pro Minute je Absender) und legt sie ab |
| `wrangler.toml` | Einstellungen für Cloudflare (Name, Ablage, Begrenzung, keine Anfrage-Protokolle) |
| `abholen.py` | holt neue Berichte auf deinen Mac nach `Dokumente › Lumora-Berichte › Eingang`, prüft sie dort ein zweites Mal und speichert nur Text |

**Datenschutz:** Gespeichert werden nur die ZIP-Datei und die Beschreibung des Nutzers, keine
IP-Adresse und keine Kopfzeilen. Die IP dient nur kurz als Schlüssel für die Begrenzung. Berichte
löschen sich nach 90 Tagen von selbst. Cloudflare sieht als Betreiber technisch die Verbindung,
der Worker merkt sich davon aber nichts. Anfrage-Protokolle („Observability“) sind ausgeschaltet.

## Einrichten (einmalig, etwa 10 Minuten)

Du brauchst Node.js (ist auf deinem Mac vorhanden) und ein kostenloses Cloudflare-Konto:
<https://dash.cloudflare.com/sign-up>.

Im Terminal, im Ordner `tools/report-inbox`:

1. Bei Cloudflare anmelden (öffnet den Browser):

   ```bash
   npx wrangler login
   ```

2. Ablage anlegen:

   ```bash
   npx wrangler kv namespace create berichte
   ```

   Die ausgegebene `id` in `wrangler.toml` bei `HIER_DIE_KV_ID_EINTRAGEN` eintragen.

3. Worker veröffentlichen:

   ```bash
   npx wrangler deploy
   ```

   Am Ende steht die Adresse, z. B. `https://lumora-berichte.<dein-name>.workers.dev`.

4. Zugangsschlüssel zum Abholen festlegen (ein langes Zufallspasswort, z. B. aus
   `openssl rand -hex 24`; gut aufheben, etwa im Passwort-Manager):

   ```bash
   npx wrangler secret put ADMIN_KEY
   ```

5. Die Adresse aus Schritt 3 in `tools/lumora-sync/lumora_sync_gui.py` bei `REPORT_URL` eintragen
   und das Release-Paket neu bauen. Ab dann zeigt Lumora Sync bei „Problem melden“ den Knopf
   **Anonym senden**.

   Ausprobieren, ohne den Code zu ändern:

   ```bash
   LUMORA_REPORT_URL=https://lumora-berichte.<dein-name>.workers.dev python3 tools/lumora-sync/lumora_sync_gui.py
   ```

## Berichte abholen

```bash
python3 tools/report-inbox/abholen.py https://lumora-berichte.<dein-name>.workers.dev
```

Das Skript nimmt den `ADMIN_KEY` aus dem Schlüsselbund (Eintrag `lumora-berichte`), aus
`LUMORA_ADMIN_KEY` oder fragt danach. Es lädt alle neuen Berichte herunter und zeigt jeweils die
Beschreibung des Nutzers. Schon abgeholte Berichte werden
übersprungen. Jeder Bericht trägt die Nummer, die der Nutzer in Lumora Sync gesehen hat, so findest
du ihn wieder, wenn sich jemand auf GitHub darauf bezieht.

Jeder Bericht landet als eigener Ordner `Eingang/<Datum>/<Uhrzeit>_<Nummer>/` mit `lumora.log`,
`boot.log` und `settings.txt` (soweit vorhanden), `info.json` (Betriebssystem, freier Speicher, Spiele
je System) und bei Bedarf `note.txt`.

**Nur diese Dateien kommen durch.** Der Worker entpackt jede ZIP vollständig und weist sie ab, wenn
sie eine andere Datei enthält, eine Datei kein reiner UTF-8-Text ist (Steuerzeichen außer Tab und
Zeilenumbruch gelten als Binärdaten), zu groß ist (Protokolle 512 KB, übrige Dateien 64 bzw. 16 KB)
oder wenn sich irgendwo in der ZIP etwas verstecken könnte: Daten davor, dazwischen oder dahinter,
Kommentare, Zusatzfelder, Verschlüsselung, gefälschte Größen. `info.json` muss gültiges JSON sein.
Die Liste steht in `ALLOWED` in `worker.js`; Lumora Sync bereitet die Dateien passend auf
(`REPORT_LIMITS` in `lumora_sync_gui.py`), auch beschädigte Protokolle mit Null-Bytes.

**Zweite Prüfung auf dem Mac.** `abholen.py` verlässt sich nicht auf den Server: Es prüft jeden
Bericht mit denselben Regeln noch einmal (`check_zip`), auch für den Fall, dass der Worker einen
Fehler hätte oder jemand an das Cloudflare-Konto käme. Auf dem Mac landet nie die ZIP, sondern nur
die erlaubten Dateien als reiner Text mit festen Namen und ohne Ausführungsrecht. Ordnernamen bildet
das Skript selbst nach einem festen Muster; Namen vom Server, die nicht passen (etwa mit `../`),
werden übersprungen. Verworfene Berichte stehen im Protokoll und in `Eingang/.abgewiesen.txt` und
werden nicht erneut geladen.

### Automatisch abholen und Bescheid bekommen

```bash
python3 tools/report-inbox/abholen.py https://lumora-berichte.<dein-name>.workers.dev --einrichten
```

Fragt einmal nach dem `ADMIN_KEY` und legt ihn im Schlüsselbund ab. Danach holt ein
Hintergrunddienst (launchd) alle 30 Minuten und nach jeder Anmeldung neue Berichte ab und zeigt eine
Mitteilung, sobald welche da sind. Ohne Internet passiert einfach nichts; passt der Schlüssel
nicht, kommt ebenfalls eine Mitteilung. Protokoll: `~/Library/Logs/lumora-berichte.log`.

Beenden:

```bash
python3 tools/report-inbox/abholen.py --entfernen
```

Den Schlüssel entfernt das nicht; dafür `security delete-generic-password -s lumora-berichte`.

## Grenzen des kostenlosen Tarifs

Workers KV erlaubt 1000 neue Berichte pro Tag und 1 GB Speicher. Ein Bericht hat meist nur einige
KB, höchstens 2 MB. Wird es je knapp, lässt sich die Ablage auf R2 umstellen.
