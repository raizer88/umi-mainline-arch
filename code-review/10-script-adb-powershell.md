# Review 10 — Script PowerShell/ADB di servizio e prelievo parti

Scope: script in `tools/` e `scripts/` elencati nel task. Sola lettura codice, nessun adb eseguito.

## Finding

### tools/fb.ps1

- **MEDIA** `fb.ps1:152-160,182` — `Done` (che fa `adb kill-server`, riga 83) è bypassato dai rami `exit 0/1/2/3` di `tobl`/`boot` e dall'`exit 0` di successo a riga 182: il daemon adb eredita gli handle stdout del chiamante e il wrapper resta in attesa di EOF — esattamente il blocco che `Done` doveva evitare.
  Fix minimo: sostituire quegli `exit` con `Done <code>`.
- **MEDIA** `fb.ps1:63` — `Get-State` dichiara `FASTBOOT` se l'output contiene la parola `fastboot`, senza confrontare il seriale (`$selPat` è usato solo per adb, riga 65): con più dispositivi la macchina a stati erra su un fastboot altrui e `tobl`/`boot` partono convinti.
  Fix minimo: cercare `$selPat + '\s+fastboot'` anche qui.
- **MEDIA** `fb.ps1:44-46` (identico in `pull-part.ps1:54-56`) — quoting per il `.bat`: un argomento con `"` non viene escapato (si avvolge solo tra virgolette), e `%VAR%`, `&`, `^` non sono neutri in cmd; la codifica ASCII corrompe inoltre exe/path con caratteri non-ASCII in `?`.
  Fix minimo: raddoppiare le `"` interne e rifiutare argomenti contenenti `"`/`%`, o passare gli argomenti via `Start-Process -ArgumentList` con redirect su file.
- **MEDIA** `fb.ps1:164-184` — l'exit code di `fastboot boot` non è mai letto: un rifiuto immediato dell'ABL viene annunciato solo dopo `WatchSec` secondi come "silenziosamente respinto". Inoltre `$left` scatta alla prima osservazione fuori da fastboot e il guard `>4s` (riga 178) è rispetto a `$t1` (prima del download), quindi un drop USB transitorio durante il salto/error-handling dell'ABL viene letto come "ABL ha davvero saltato" (riga 182).
  Fix minimo: controllare `$r.Exit`; confermare il successo solo dopo `N` osservazioni consecutive fuori da fastboot (o ADB/gadget visto).
- **BASSA** `fb.ps1:141-147` — il polling chiama `Get-State` (fino a 2×10s di timeout) ogni 500ms: il bound reale può sforare `$ToBlSec` di molto. `fb.ps1:43` lascia inoltre il file temporaneo creato da `GetTempFileName()` senza `.bat` mai cancellato.
  Fix minimo: deadline con margine sui timeout interni; riusare `$so + '.bat'` come in pull-part.

### tools/pull-part.ps1

- **ALTA** `pull-part.ps1:67-74` — `Get-DevState` usa `-match 'device'` senza ancore sull'output di `adb get-state`: gli errori `error: device unauthorized.` e `device 'X' not found` contengono `device` → ritorna `DEVICE` per un device non autorizzato/assente, e il `dd` successivo parte (e fallisce) nel contesto sbagliato senza dirlo.
  Fix minimo: match ancorato `^\s*(device|recovery)\s*$` sull'output ripulito.
- **ALTA** `pull-part.ps1:59` — allo scadere del timeout, `$p.Kill()` uccide solo il processo `.bat`/cmd, non l'albero: `adb.exe` figlio resta vivo (a differenza di fb.ps1 riga 50 che usa `taskkill /T /F`), può continuare a scrivere il file di destinazione mentre lo script procede, e si accumulano adb orfani tra una chiamata e l'altra.
  Fix minimo: stesso `taskkill /PID $p.Id /T /F` di fb.ps1.
- **MEDIA** `pull-part.ps1:93` — dopo `reboot recovery` il wait accetta anche `DEVICE` (Android normale): se il riavvio in recovery è fallito, `dd … of=/tmp/…` (riga 105) gira in Android, dove `/tmp` non è uno spazio scrivibile per la shell adb, o nel migliore dei casi il dump è nel contesto sbagliato dichiarato come riuscito.
  Fix minimo: accettare solo `RECOVERY` dopo il reboot; `DEVICE` = errore esplicito.
- **MEDIA** `pull-part.ps1:86,101,106,120` — ogni ramo di errore usa `break` e lo script finisce sempre con exit code 0: un chiamante automatico non distingue successo da fallimento. Stesso difetto in `identify-touch.ps1:88` e `adb-info.ps1:35` (vedi sotto).
  Fix minimo: `exit 1` nei rami di errore (e `exit 0` solo alla fine del ramo `pull` riuscito).
- **MEDIA** `pull-part.ps1:110-116` — se `adb pull` fallisce a metà, il file parziale resta in `dump\<part>.img` con il nome finale e indistinguibile da un dump completo nei run successivi; nessuna verifica di dimensione vs partizione.
  Fix minimo: pull su `<part>.img.tmp` + rename solo a successo, e confronto con la size da `/sys/block/by-name`/`ls -l` remota.
- **BASSA** `pull-part.ps1:6` vs `20-27` — l'header promette `-RebootFirst`, il blocco `param` non lo definisce: l'esempio documentato fallisce con "parameter cannot be found". Fix minimo: aggiungere `[switch]$RebootFirst` e usarlo, o correggere l'header.
- **BASSA** `pull-part.ps1:23,103-107` — `$Part` non è validato: `/`, `;`, spazi finiscono nel comando shell sul device (`adb shell` riunisce gli argomenti) e nel path locale. Fix minimo: `^[A-Za-z0-9_-]+$` su `$Part`.

### tools/watch-usb.ps1

- **ALTA** `watch-usb.ps1:44-45` — `Get-GadgetDevices` chiama `Get-PnpDevice` senza `-PresentOnly`: i dispositivi fantasma/disconnessi restano nel Device Manager, quindi gadget mai apparso (o già scollegato) risulta presente dal primo giro e il watcher dichiara "kernel arrivato in userland" a vuoto. Confronta fb.ps1:104 che usa `-PresentOnly` correttamente.
  Fix minimo: `Get-PnpDevice -PresentOnly`.
- **MEDIA** `watch-usb.ps1:8` vs `18` — l'header cita `PID_0104`, il default è `0105`. `docs/FIELD-REPORT.md:131-132` e `docs/NETWORK.md:86-87` confermano: il gadget è stato bumpato a `0105` proprio perché Windows cacheava i descrittori di `0104`, quindi il default è giusto e l'header è stale. Restano stale anche `docs/RUNBOOK.md:94,241`, `docs/notes/RISK-AUDIT-2.md:220,278`, `docs/notes/SUCCESS-PATH.md:19,148`, `docs/TESTLOG.md:263` (tutti promettono di guardare `0104`): chi segue il runbook aspetta un ID che non apparirà mai.
  Fix minimo: aggiornare header e quei docs a `0105`.
- **MEDIA** `watch-usb.ps1:85,100-108` — viene aperta la prima COM libera senza filtro VID, e soprattutto `$sp` non viene mai riaperto: dopo un reboot del device la porta sparisce, `ReadExisting` lancia e il `catch { }` a riga 107 inghiotte tutto per sempre — il watcher resta muto proprio nei run successivi al primo boot. `$ErrorActionPreference='SilentlyContinue'` (riga 23) nasconde anche i fallimenti di scrittura del log.
  Fix minimo: su errore di lettura chiudere `$sp` e riprovare l'apertura nel giro successivo; loggare l'errore una volta.
- **MEDIA** `watch-usb.ps1:69-119` — nessun exit code distinto: timeout senza gadget esce 0 come un run riuscito.
  Fix minimo: `exit 1` se a fine timeout il gadget non è mai stato visto.
- **BASSA** `watch-usb.ps1:119` — la diagnosi "<5s / >8s" è hardcoded con buco 5-8s non spiegato; resta una regola empirica spacciata per conclusione. Da verificare sul device.

### tools/identify-touch.ps1

- **MEDIA** `identify-touch.ps1:20-23,28-30,40,46` — nessuna gestione errori: `Run` non controlla `$LASTEXITCODE` e cattura solo l'output (con `$ErrorActionPreference='Continue'` un `adb` assente o `unauthorized` diventa testo nel log, indistinguibile da un device senza touch), e `wait-for-device` (riga 46) non ha timeout — può bloccare lo script indefinitamente dopo che il loop di attesa ha già dato esito positivo.
  Fix minimo: loggare `$LASTEXITCODE` per comando e mettere timeout su `wait-for-device`.
- **BASSA** `identify-touch.ps1:40` — `adb get-state` senza timeout: se il daemon è bloccato, il loop di attesa (riga 37) non rispetta mai `$Timeout`. Inoltre a riga 43 `$st` è usato nel log anche se il loop non è mai entrato.
  Fix minimo: timeout anche sul polling tramite `Run-TO` come in pull-part.

### tools/adb-info.ps1

- **BASSA** `adb-info.ps1:12-17` — stesso difetto di `identify-touch`: exit code mai letti, errori adb (device unauthorized/offline) finiscono nel log come output normale; a riga 28-31 gli `event5` e i path DT sono hardcoded — su un device diverso il dump è vuoto ma lo script esce comunque 0 (riga 35, nessun exit code).
  Fix minimo: loggare exit code; risolvere `event*` da `/sys/class/input` invece di hardcodarlo.

### tools/verify.ps1

- **MEDIA** `verify.ps1:32-47,51-86` — le sezioni 1-2 gestiscono assenza file, ma la 3 presuppone modelli rigidi: `Get-ChildItem "out\boot-umi-*.img"` (riga 51) ignora boot image con altri nomi (es. `boot.img`), e il python inline (righe 55-80) è scritto in `$env:TEMP\umi-chk-bootimg.py` con nome fisso: due run concorrenti si sovrascrivono a vicenda, e un errore di sintassi nel caso limite maschera un boot.img cattivo come "tutti ok" se `$LASTEXITCODE` viene letto dopo un comando intermedio.
  Fix minimo: nome temporaneo univoco (`[IO.Path]::GetRandomFileName()`), lettura immediata di `$LASTEXITCODE` dopo ogni `& python`.
- **BASSA** `verify.ps1:94-96` — soglia hardcoded `1350*1024` per il limite initramfs, scollegata da qualsiasi costante dichiarata altrove: se il layout ABL/ramoops cambia, il check passa silenziosamente con un initramfs che copre ramoops. Fix minimo: leggere il limite da un config comune o derivarlo dall'header boot.img.

### tools/serial-cmd.ps1

- **MEDIA** `serial-cmd.ps1:45-55` — `Read-Window` legge per una finestra fissa (`$Wait`, default 1500ms) senza rilevare fine risposta (prompt/echo): comandi con output più lungo di `$Wait` vengono troncati a metà nel log senza alcun avviso, e nel caso di `identify-touch.ps1:29` (`-Wait 600`) si perde qualunque output lento. Non esiste nemmeno un marker di timeout.
  Fix minimo: terminare quando non arrivano byte per `N` ms consecutivi o alla comparsa del prompt, e loggare `TIMEOUT-TRUNCATED` a finestra scaduta con byte ancora in arrivo.
- **BASSA** `serial-cmd.ps1:31-32,42-43` — `$Port='COM3'` hardcoded: su un PC dove la CDC-ACM è enumerata su altra COM, lo script apre la porta sbagliata o fallisce con `OPEN-FAILED` senza dire quale porta è quella giusta. Fix minimo: auto-detect del VID_1D6B come in watch-usb, o messaggio con l'elenco COM presenti.

### tools/img-grep.ps1 e tools/img-count.ps1

- **MEDIA** `img-grep.ps1:5-16`, `img-count.ps1:5-9` — nessuno dei due controlla che `$Path` esista: un path errato solleva `ReadAllText` e lo script muore con stack trace PS invece di un messaggio. Inoltre `img-grep` usa `Ordinal` (case-sensitive) mentre la ricerca binaria per stringhe kernel è tipicamente case-insensitive sui simboli: un needle con maiuscola diversa dà 0 hit fuorvianti. Fix minimo: `Test-Path` con exit 2; opzione `-CaseSensitive` esplicita.
- **BASSA** entrambi — encoding Latin-1 (28591) è corretto per il grep binario, ma `$t.Length` riportato è in caratteri, non byte: per file con byte ≥128 il conteggio "chars" non corrisponde alla dimensione su disco. Solo cosmetico. Fix minimo: loggare anche `(Get-Item $Path).Length`.

### scripts/setup-wsl.ps1

- **MEDIA** `setup-wsl.ps1:34-43` — `$existing` viene parsato da `wsl -l -q`: l'output WSL su Windows arriva in UTF-16LE; se la console non è impostata di conseguenza, `-split "`r?`n"` può produrre un singolo blob e `$existing -contains $Distro` è sempre falso → lo script tenta un `--import` su distro già registrata e fallisce a metà, o (peggio, con `-Force`) disregistra una distro viva scambiando il caso. Fix minimo: forzare output ASCII con `[Console]::OutputEncoding` o usare `wsl -l -q --all` parsato per-jeton.
- **MEDIA** `setup-wsl.ps1:71-72` — dopo `wsl --import` si verifica solo l'esistenza del VHDX: un import fallito a metà (disco pieno) che lascia un VHDX corrotto passa il check e esplode più tardi in `apk update` (riga 78) con errore WSL2 opaco. Gli exit code di `wsl --import`, `apk update` (riga 78) e `apk add` (riga 86) non sono mai controllati.
  Fix minimo: controllare `$LASTEXITCODE` dopo ogni `wsl` critico e abortire con messaggio chiaro.
- **BASSA** `setup-wsl.ps1:59-60` — regex su `alpine-minirootfs-[\d\.]+-x86_64.tar.gz`: `[\\d\\.]` non copre suffissi tipo `-rc`/`~` e `Sort-Object -Unique | Select -Last 1` sceglie lessicograficamente, non per versione (es. `3.9` > `3.20`): su branch `latest-stable` può prendere il rootfs sbagliato senza accorgersene. Fix minimo: ordinare per `[version]`.

### tools/vendor-touch-dump.sh, vendor-touch-dump2.sh, touch-root.sh

- **BASSA** `vendor-touch-dump.sh:6`, `vendor-touch-dump2.sh:3` — `mount -t debugfs none /sys/kernel/debug 2>/dev/null` senza `set -e` né check: su kernel Android recenti debugfs è già montato (ok) o l'utente non è root (fallisce in silenzio) e tutti i `grep` successivi leggono file assenti producendo output vuoto scambiato per "nessun pin configurato". Fix minimo: verificare `[ -d /sys/kernel/debug/pinctrl ]` e stampare un avviso esplicito se debugfs non è accessibile.
- **BASSA** `touch-root.sh:31-32` — assume debugfs montato senza montarlo (a differenza degli altri due): se non lo è, la sezione pinctrl è vuota. Inoltre riga 25 splits: `ls /proc/touchpanel/` con `2>/dev/null` e poi il loop su `/proc/touchpanel/*`: incoerenza cosmetica. Fix minimo: stesso mount+check degli altri script.
- Nota: nessuno dei tre richiede `set -e`: sono script di dump read-only one-shot, i fallimenti di singolo `grep`/`cat` non devono abortire il dump — comportamento corretto, da non "correggere" con `set -e`.

### scripts/tmp-probe.sh

- Pulito per lo scopo (probe Kconfig usa-versus-getter, `cd … || exit 1` presente): nessun `set -e` necessario perché ogni grep è indipendente e "nessun match" è informazione valida. Nessun finding.

### scripts/fix-stfts-crlf.sh

- **MEDIA** `fix-stfts-crlf.sh:7-9` — il loop `find … | while read` gira in subshell (sh): un eventuale `sed` fallito dentro la pipeline non propaga a `set -e` e lo script stampa comunque "già normalizzato a LF" (riga 10) anche se metà file restano CRLF. Inoltre `while read` senza `-r`/IFS gestisce male nomi con spazi/backslash, e `find | while` perde un eventuale errore di `find` stesso.
  Fix minimo: `find … -exec sed -i 's/\r$//' {} +` (propaga l'errore) o `set -o pipefail` dove disponibile; poi verificare con `grep -rl $'\r'`.
- **BASSA** `fix-stfts-crlf.sh:11` — `file "$ROOT/stfts/Kconfig"` presuppone che `Kconfig` esista: su un albero senza quel file stampa solo l'errore di `file` (niente di grave).

## Aree pulite

- `tools/fb.ps1:35-59` — il pattern timeout-via-file-redirect + `.bat` è solido per il problema reale (daemon adb ereditario sui pipe); l'unico difetto è il quoting (finding sopra).
- `tools/vendor-touch-dump.sh` (struttura) — dump read-only con `2>/dev/null` sistematici: nessun rischio di scritture accidentali su device.

## Da verificare

- `watch-usb.ps1:119` — la regola empirica "<5s / >8s" per distinguere rifiuto ABL da hang kernel precoce: non verificabile dai soli script; serve un run su device per validarla.
- `img-grep.ps1`/`img-count.ps1` — se i chiamanti passano needle con maiuscole diverse dai simboli kernel, il comportamento Ordinal dà falsi negativi; non è determinabile dalla sola lettura degli script.
- `fb.ps1:64-65` — la detection ADB considera `recovery|sideload` come `ADB`, ma `tobl` poi fa `adb reboot bootloader` (riga 129): in sideload/TWRP il comando può non esistere. Non verificabile senza device.

