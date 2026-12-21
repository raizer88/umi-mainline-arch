# Fix 03-M1 — `umi-i2c` tolto dal build: il bus attivo e' `&i2c13` (GENI)

## Modifica fatta

Rimosso `patches/umi-i2c.c` dal build standard `TOUCH=fts521`: in
`scripts/build.sh` il file non viene piu' copiato in
`$TREE/drivers/input/touchscreen/umi-i2c.c`, non vengono aggiunte la entry
Kconfig `I2C_UMI_BITBANG` ne' la riga Makefile
`obj-$(CONFIG_I2C_UMI_BITBANG) += umi-i2c.o`; il gate non pretende piu'
`check_y I2C_UMI_BITBANG` (resta `check_y TOUCHSCREEN_ST_FTS_V521`). In
`config/umi.config` tolto `CONFIG_I2C_UMI_BITBANG=y` e aggiornati i commenti
che presentavano il bit-bang come attivo. `patches/umi-i2c.c` non e' stato
cancellato; la copia di `fts521/`, la entry `TOUCHSCREEN_ST_FTS_V521` e il gate
restano. Aggiornata `docs/TOUCH.md`, dove il piano del bus bit-banged era
rimasto come indicazione attiva.

## File:righe toccati

- `scripts/build.sh:103` — commento `TOUCH=fts521`: niente piu' `umi-i2c`,
  indica `i2c_transfer` su GENI `&i2c13`.
- `scripts/build.sh:127` — commento su `fts521`: parla di `&i2c13` GENI, non
  piu' dell'adattatore bit-bang.
- `scripts/build.sh:137-138` — rimossa la copia di `patches/umi-i2c.c` in
  `.../umi-i2c.c`.
- `scripts/build.sh:139-149` — dal blocco Kconfig di `fts521` rimossa la entry
  `config I2C_UMI_BITBANG`.
- `scripts/build.sh:150-152` — rimossa l'append al Makefile di
  `obj-$(CONFIG_I2C_UMI_BITBANG) += umi-i2c.o`.
- `scripts/build.sh:357-361` — gate `TOUCH=fts521`: rimossa
  `check_y I2C_UMI_BITBANG`, resta `check_y TOUCHSCREEN_ST_FTS_V521`.
- `config/umi.config:110` — il commento del blocco touch non dice piu' che il
  bus e' bit-banged: il bus e' GENI `&i2c13`.
- `config/umi.config:342-346` — commento aggiornato e rimossa
  `CONFIG_I2C_UMI_BITBANG=y`; resta `CONFIG_TOUCHSCREEN_ST_FTS_V521=y`.
- `docs/TOUCH.md:536-538` — nota che chiarisce che il bus attivo e' GENI
  `&i2c13` e l'adattatore bit-bang non viene piu' compilato.

## Controlli eseguiti

- `git diff --check -- config/umi.config scripts/build.sh docs/TOUCH.md` -> exit 0.
- Ricerca (`rg -n -i 'I2C_UMI_BITBANG|umi-i2c|umi_i2c|bit-?bang'`) su
  `scripts/build.sh` e `config/umi.config`: nessun simbolo/riga di build; in
  `config/umi.config` restano solo i commenti storici su `patches/umi-i2c.c`
  (`:343`) e sul bit-bang dismesso (`:110`). Nessun match in `scripts/build.sh`.
- Confermato che in `scripts/build.sh` la copia di `fts521/` (`:135-137`) e le
  entry Kconfig/Makefile `TOUCHSCREEN_ST_FTS_V521` (`:139-151`) restano;
  `CONFIG_TOUCHSCREEN_ST_FTS_V521=y` resta in `config/umi.config:346`.
- Riletto il diff dei tre file e verificato che le modifiche estranee gia'
  presenti nel working tree sono rimaste invariate; `config/umi.config` e'
  stato modificato preservando i byte non toccati (file misto UTF-8/GBK).
- Tentato `bash -n scripts/build.sh`: in questa sessione Git Bash fallisce con
  `couldn't create signal pipe, Win32 error 5` (exit `-1073741502`), come nelle
  note precedenti; nessun parser shell ha quindi validato la sintassi. Nessuna
  build, nessuno script del progetto e nessun test runtime eseguiti.

## Dubbi

- `docs/TOUCH.md:532-534` conserva la descrizione storica del piano bit-bang
  (rimosso dal build), seguita dalla nota di aggiornamento; non ho riscritto il
  racconto del bring-up.
- `dts/sm8250-xiaomi-umi-touch.dtsi:18-20` continua a citare
  `patches/umi-i2c.c` come riferimento nel commento DT; e' fuori dalla zona
  consentita e non l'ho toccato.
- Resta `# CONFIG_TOUCHSCREEN_FTS_UMI is not set` in `config/umi.config:109`
  (inerte, dalla fix A3); non l'ho toccato.
- La verifica che il kernel costruisca senza `I2C_UMI_BITBANG` e che `fts521`
  usi solo `&i2c13` e' statica: non ho eseguito build.
