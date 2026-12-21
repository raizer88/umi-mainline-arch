# Fix 03-M3 — `fts_resume()` non accende piu' il controller spento di proposito

## Modifica fatta

In `fts_resume()` tolto il ramo `if (!ts->powered) { fts_power_on(ts); ... }`.
Il resume ripristina lo scan solo se il controller era gia' acceso e in
scansione prima del suspend: condizione `ts->powered && ts->scanning &&
!ts->awake`, con la stessa `fts_set_scan_mode(..., FTS_SCAN_MT)` e
`ts->awake = true` che c'erano gia'. Se `powered` e' false (probe che non
accende nulla, oppure `enable 0`), il resume non chiama `fts_power_on()`, non
commuta il reset e non alza i rail. `fts_suspend()` non e' stato toccato: non
spegne i regolatori, quindi non serve un flag `was_powered`. Nessun nuovo
`schedule_delayed_work(&ts->poll_work, ...)` aggiunto nel resume.

## File:righe toccati

- `patches/fts-umi.c:1890-1895` — rimosso il ramo `!ts->powered` con
  `fts_power_on()`; resta solo il ripristino scan condizionato a
  `ts->powered && ts->scanning && !ts->awake`.
- Nuovo file `code-review/verifica-fix-20261220/fix-03-M3-fts-resume-power.md`.

## Controlli eseguiti

- `git diff --check -- patches/fts-umi.c` -> nessun errore.
- Riletto `fts_resume()` (`patches/fts-umi.c:1885-1906`) e il diff del solo
  ramo modificato: nessuna chiamata a `fts_power_on()` nel resume, condizione
  di scan come da indicazione, resto della funzione invariato.
- Verificato staticamente lo stato di `fts_power_off()` (`:1313-1331`, azzera
  `scanning`, `powered` e `awake`) e di `fts_suspend()` (`:1864-1883`, non tocca
  i regolatori).
- Nessuna build, nessuno script del progetto e nessun test runtime eseguiti
  (vincolo di modalita').

## Dubbi

- Il `schedule_delayed_work(&ts->poll_work, ...)` che era gia' presente in
  `fts_resume()` (`:1901-1902`) e' un finding separato (#5 BASSA) e non l'ho
  toccato: questo intervento si limita al #4 e non aggiunge alcun delay work.
- `patches/fts-umi.c` non e' compilato dal build standard dopo la fix A3/03M1;
  la verifica e' solo statica.
