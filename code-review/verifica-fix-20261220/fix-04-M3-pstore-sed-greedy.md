# Fix 04-M3 — il `sed` che rimuove i parametri `pstore_blk` si ferma a spazio o virgoletta

## Modifica fatta

In `scripts/enable-pstore-blk.sh` il pattern della `sed` di pulizia è passato da `[^"]*` a `[^ "]*`: il match si ferma al primo spazio o alla virgoletta di chiusura. Così, con `CONFIG_CMDLINE="console=tty0 pstore_blk.blkdev=8:15 console=ttyMSM0,115200n8 loglevel=8"`, viene rimosso solo ` pstore_blk.blkdev=8:15` e restano `console=tty0`, `console=ttyMSM0,115200n8` e `loglevel=8`. Un `pstore_blk.*` in fondo (anche più di uno) viene ancora rimosso e lascia intatti i parametri precedenti. Ho aggiunto accanto alla `sed` un commento con quell'esempio di CMDLINE (parametri prima e dopo).

## File:righe toccati

- `scripts/enable-pstore-blk.sh:32-33` — commento con l'esempio e spiegazione del limite di match.
- `scripts/enable-pstore-blk.sh:34` — pattern `[^ "]*` al posto di `[^"]*` (resto della riga invariato).

## Controlli eseguiti

- `git diff --check -- scripts/enable-pstore-blk.sh` — pulito; `git diff -- scripts/enable-pstore-blk.sh` riletto (la diff include anche le modifiche preesistenti del file; la modifica di questo fix è solo `:32-34`).
- Pattern estratto dalla riga 34 ed equiparato alla BRE della `sed` in regex Python; `re.sub` su CMDLINE di prova:
  - `pstore_blk.blkdev` in mezzo a `console=tty0` e `console=ttyMSM0,115200n8 loglevel=8` → restano tutti e tre i parametri non `pstore_blk`;
  - `pstore_blk.blkdev` in fondo e tre parametri `blkdev`/`best_effort`/`kmsg_size` in fondo a `console=tty0 loglevel=8` → resta `console=tty0 loglevel=8`;
  - parametri misti in mezzo e in fondo → restano solo i parametri non `pstore_blk` nell'ordine originale.
- Nessuna build e nessuno script del progetto eseguito; `bash -n`/WSL non disponibili in sandbox (`Win32 error 5` / `Wsl/E_ACCESSDENIED`), quindi niente prova con la `sed` reale. Anche `sed.exe` di Git Bash è bloccato dallo stesso errore della sandbox.

## Dubbi

- Il pattern continua a richiedere uno spazio davanti a `pstore_blk.` (come prima). Un parametro immediatamente dopo la virgoletta di apertura di `CONFIG_CMDLINE` non viene rimosso; non è il caso descritto nel finding e non ho cambiato il comportamento.
- La `sed` è verificata solo per equivalenza di regex, non eseguita nell'ambiente: la conferma su `sed` GNU reale resta da fare.
