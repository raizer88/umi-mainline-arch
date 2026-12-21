# Fix 04-M2 — `REPO` da `$(CURDIR)` e quotatura dei valori verso WSL

## Modifica fatta

`REPO` è ora `$(CURDIR)` invece di `lastword $(MAKEFILE_LIST)`: con `make -C <repo>` GNU make aggiorna `CURDIR`; in WSL il valore è già `/...` e il ramo `wslpath` non viene usato. È documentato il vincolo per cui si deve eseguire dalla root o con `make -C`: `make -f /path/Makefile` da un'altra cwd usa quest'ultima. Il ramo Windows continua a passare da `wslpath` fra doppi apici.

Ho aggiunto `sh_quote`, che racchiude fra apici singoli un valore e trasforma gli apici interni in `'\''`; `ENV` quota `TREE`, `JOBS` e `TC`, `dtb` quota il proprio `TREE`. `build`/`dtb` passano a `sh_quote` l'intero script `sh -c` (con le assegnazioni già quotate), preservando i doppi apici interni di `wslpath`/`cd`; `pack` quota `NAME`. Con valori senza spazi restano gli stessi argomenti/env; con spazi (e apici) i valori arrivano interi. `initramfs` non richiede altre modifiche: già usava `"$(REPO_WSL)/scripts"`.

## File:righe toccati

- `Makefile:14-16` — vincolo root/`make -C` documentato (la riga 14 `#` mantiene invariato l'output di `help`).
- `Makefile:25-29` — `sh_quote`, `ENV` quotato, `REPO := $(CURDIR)`.
- `Makefile:35-37` — rimosso dai «Known limits» il limite sugli spazi.
- `Makefile:57` — `build` racchiude l'intero script con `sh_quote`.
- `Makefile:60` — `dtb` quota `TREE` e racchiude l'intero script.
- `Makefile:67` — `pack` quota `NAME`.

## Controlli eseguiti

- `git diff --check -- Makefile` — pulito.
- `git diff -- Makefile` riletto.
- Controllo statico con `shlex.split` (Python inline, non uno script del repo): modellando `sh_quote`, un `REPO` come `C:/dev/umi repo` produce un solo argomento `-c`; `TREE='/root/my tree'` e `TC='gcc'\''s'` arrivano interi al comando guest; `NAME` con spazi o apici resta un solo argomento.
- Nessuna build e nessuno script del progetto eseguiti. `make` non è disponibile nell'host; i tentativi con `sh.exe` e WSL sono stati negati dalla sandbox (`Win32 error 5` / `E_ACCESSDENIED`), quindi non è stata fatta una prova reale di make o WSL.

## Dubbi

- Il vincolo `$(CURDIR)` è quello documentato: senza `-C`, `make -f` da un'altra cwd non trova più il Makefile dalla sua posizione. Le chiamate previste dalla root o con `make -C` funzionano anche da WSL perché `CURDIR` è già un percorso assoluto `/...`.
- Restano invariati i limiti preesistenti dichiarati in `Makefile:37-48` per `$` nel path, percorsi MSYS `/c/...` e UNC; la verifica su make Windows/WSL reale resta da fare.
