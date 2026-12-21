# Fix 01-M2 — `recovery_dtbo` non entra nel body con header v0

## Modifica fatta

In `BootImg.pack`, `self.recovery_dtbo` viene aggiunto a `parts` solo se `self.header_version >= 1`: con header v0 non viene più concatenato dopo `second` né allineato. Se l'header è v0 e il payload `recovery_dtbo` non è vuoto, `pack()` solleva `ValueError` prima di costruire `body`, quindi prima di qualsiasi scrittura. In `cmd_pack`, dopo aver determinato la versione effettiva dell'header, un `--recovery-dtbo` esplicito con header v0 stampa un errore chiaro e restituisce 2 prima di chiamare `pack()` e aprire l'output (anche se il file passato è vuoto). Il caso v0 senza recovery resta invariato e i rami v1/v2 mantengono payload, offset, SHA1 e self-check esistenti.

## File:righe toccati

- `tools/bootimg.py:214-215` — guardia `ValueError` in `BootImg.pack` per header v0 con payload `recovery_dtbo`.
- `tools/bootimg.py:223-225` — `recovery_dtbo` incluso in `parts` solo con `header_version >= 1`.
- `tools/bootimg.py:377-379` — rifiuto esplicito in `cmd_pack` di `--recovery-dtbo` con header v0, con ritorno 2 prima di `pack()` e dell'apertura dell'output.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore.
- `git diff --check -- tools/bootimg.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguito; `bootimg.py` non è stato eseguito e il comportamento a runtime non è stato provato.

## Dubbi

- Nessun dubbio sulla correzione; la verifica runtime resta non eseguita per vincolo di turno.
