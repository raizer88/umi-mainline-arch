# Fix 01-M1 — il template conserva `recovery_dtbo` in `cmd_pack`

## Modifica fatta

In `cmd_pack`, quando `--recovery-dtbo` non è passato e il template è v1/v2 (header v1+ e `t.recovery_dtbo_size > 0`), `b.recovery_dtbo` viene copiato da `t.recovery_dtbo`; `b.recovery_dtbo_size` è poi ricalcolato con `len(b.recovery_dtbo)`, come già faceva il codice. Il calcolo di `recovery_dtbo_offset` in `BootImg.pack` non è stato toccato: con la sezione ereditata non vuota vale quello fisico già introdotto dal fix A1. Un `--recovery-dtbo` esplicito continua ad avere precedenza sul template; senza template e senza `--recovery-dtbo` il ramo `else` mantiene `b.recovery_dtbo = b""` e size 0. Con template v0 non si eredita (l'header non ha i campi recovery).

## File:righe toccati

- `tools/bootimg.py:335-341` — scelta del payload `recovery_dtbo` in `cmd_pack`.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore.
- Nessuna build e nessuno script del progetto eseguito; il comportamento a runtime non è stato provato eseguendo `bootimg.py`.

## Dubbi

- Un template che dichiara `recovery_dtbo_size > 0` ma è troncato verrebbe ereditato con la lunghezza effettivamente letta da `parse` (che non valida i bounds: finding distinto, non toccato).
