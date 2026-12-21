# Fix A3 — `patches/fts-umi.c` non compilato dal build standard

## Modifica fatta

Rimosso da `scripts/build.sh` il blocco che, con `TOUCH=fts521` (default) e incondizionatamente, copiava `patches/fts-umi.c` in `$TREE/drivers/input/touchscreen/fts-umi.c` e aggiungeva le entry `TOUCHSCREEN_FTS_UMI` a Kconfig/Makefile. Le due variabili `FTS_K` e `FTS_MK` sono state mantenute (senza il blocco) perché i rami `fts521` e `stfts` continuano a usarle. Il blocco `TOUCH=stfts` non è stato toccato e `patches/fts-umi.c` non è stato cancellato.

Aggiornati i riferimenti al driver attivo in documentazione e configurazione: ora indicano `fts521/` come driver compilato e `patches/fts-umi.c` come versione vecchia storica non compilata.

## File:righe toccati

- `scripts/build.sh:99-100` — restano solo le definizioni di `FTS_K` e `FTS_MK`; rimosso il blocco che copiava `patches/fts-umi.c` e aggiungeva `config TOUCHSCREEN_FTS_UMI` / `obj-$(CONFIG_TOUCHSCREEN_FTS_UMI) += fts-umi.o`.
- `docs/TOUCH.md:5` — `**Driver:** \`fts521/\` (port mainline; \`patches/fts-umi.c\` e' la versione vecchia e non viene compilata)`.
- `config/umi.config:104` — il commento del blocco touch punta a `fts521/` e precisa che `patches/fts-umi.c` è la versione vecchia non compilata.
- `config/umi.config:344-345` — il commento sul driver spiega che il vecchio `patches/fts-umi.c` resta solo come riferimento storico.

## Controlli eseguiti

- Lettura del diff e del contesto di `scripts/build.sh`, `docs/TOUCH.md` e `config/umi.config`.
- `grep -n fts-umi scripts/build.sh`: resta solo il commento storico alla riga 128 (`目的不是替换 fts-umi...`); nessuna copia, nessuna entry Kconfig/Makefile.
- `git diff --check -- scripts/build.sh docs/TOUCH.md config/umi.config`: nessun errore.
- `git diff -- config/umi.config` conferma che, oltre ai due commenti aggiornati, il file conserva le modifiche preesistenti del working tree (`CPUFREQ_HW`/`QCOM_CPR` rimossi, `CONFIG_SND_SOC_SM8250=m` in coda); il file è misto UTF-8/GBK ed è stato modificato preservando i byte non toccati.
- Tentativo di `bash -n scripts/build.sh`: non eseguibile in questa sessione (WSL `E_ACCESSDENIED`; Git Bash fallisce con `couldn't create signal pipe, Win32 error 5`), quindi la sintassi shell non è verificata da un parser, solo per lettura. Nessuna build, nessuno script del progetto e nessun test runtime eseguiti.

## Dubbi

- In `config/umi.config:109` resta `# CONFIG_TOUCHSCREEN_FTS_UMI is not set` e in `scripts/build.sh` il blocco `TOUCH=stfts` continua a emettere la stessa riga: si riferiscono a un simbolo che ora nessuno aggiunge a Kconfig. Non li ho toccati perché la decisione chiede solo i commenti in config e vieta di modificare il blocco `stfts`; sono righe inerti.
- Il commento a `scripts/build.sh:126-129` (`目的不是替换 fts-umi...`) è ora storico: la decisione consente di lasciare eventuali commenti storici, quindi non l'ho riscritto.
- Non è stato possibile verificare con build che il default `TOUCH=fts521` risolva `CONFIG_TOUCHSCREEN_ST_FTS_V521=y` e che a `stfts` non manchi nulla: i controlli sono solo testuali/diff.
