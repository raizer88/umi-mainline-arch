# Fix A7 — gate di build per simplefb / DRM_SIMPLEDRM

## Modifica fatta

In `scripts/build.sh` il gate di `[4/6]` legge il `.config` effettivo tramite `cfgval`
(quindi `$OUT/.config`, già passato a `olddefconfig`) e applica la mutua esclusione:
`DRM_SIMPLEDRM=y` con `FB_SIMPLE` chiuso è accettato; `FB_SIMPLE=y` con
`DRM_SIMPLEDRM` chiuso è accettato; entrambi accesi o nessuno dei due `=y` fanno
fallire il gate. `DRM_SIMPLEDRM` e `FB_SIMPLE` sono stati tolti dalle rispettive
liste di controlli incondizionati. `RANDOMIZE_BASE` e `WERROR` restano in `check_n`.

Non ho modificato `scripts/set-console-path.sh`: il commento aggiornato descrive già
correttamente la mutua esclusione e la modalità `simplefb`.

## File:righe toccati

- `scripts/build.sh:334-352` — aggiunta `check_console_path`, che usa `cfgval` e
  considera accesi `y`/`m` (come `check_n`), ma richiede esattamente un `=y`.
- `scripts/build.sh:353` — rimosso `DRM_SIMPLEDRM` dal ciclo `check_y`
  incondizionato.
- `scripts/build.sh:376` — chiamata a `check_console_path`.
- `scripts/build.sh:380` — rimosso `FB_SIMPLE` dal ciclo `check_n`
  incondizionato; il ciclo resta `RANDOMIZE_BASE WERROR`.

## Controlli eseguiti

- Riletti il diff e il contesto di `scripts/build.sh` e `scripts/set-console-path.sh`.
- `git diff --check -- scripts/build.sh scripts/set-console-path.sh` → exit 0.
- `grep` su `scripts/build.sh`: nessun `check_y DRM_SIMPLEDRM` né `check_n FB_SIMPLE`
  incondizionato residuo; il nuovo controllo è chiamato una volta.
- Tentato `bash -n` con Git Bash: fallisce nell'ambiente con
  `couldn't create signal pipe, Win32 error 5` (exit code `-1073741502`), quindi la
  sintassi shell è controllata a occhio, non da un parser.
- Nessuna build, nessuno script del progetto, nessun `olddefconfig` e nessun test
  runtime eseguiti, come richiesto.

## Dubbi

- La prova dei casi (solo DRM, solo simplefb, entrambi, nessuno) è solo statica:
  non ho potuto eseguire il gate in una shell né una build.
- Come per `check_n`, anche `=m` è trattato come acceso; una configurazione con un
  solo `=m` e nessun `=y` viene rifiutata. È coerente con il requisito «esattamente
  un `=y`».
