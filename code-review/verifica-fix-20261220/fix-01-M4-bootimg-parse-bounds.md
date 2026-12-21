# Fix 01-M4 — `BootImg.parse` valida header minimo e bounds delle sezioni

## Modifica fatta

In `BootImg.parse` il controllo preliminare ora distingue magic errato e file più corto di 1632 byte (entrambi `ValueError`); dopo l'unpack del header base calcola il minimo per versione (`v0` 1632, `v1` 1648, `v2` 1660, anche per `header_version > 2`) e rifiuta con `ValueError` un header troncato prima di leggere i campi estesi v1/v2.

La lettura delle sezioni non usa più slice diretti: una helper locale `take(name, size)` per kernel, ramdisk, second (sempre), recovery_dtbo (v1/v2) e dtb (v2) verifica `off + size <= len(data)` prima di ritagliare, solleva `ValueError` con nome sezione, offset, size dichiarato e lunghezza del file, e avanza `off` con `align(...)` solo dopo aver ottenuto lo slice. `trailing` resta `data[off:]`. Il layout di scrittura (`pack`) non è stato toccato.

## File:righe toccati

- `tools/bootimg.py:82-85` — separati magic errato e header base troncato (< 1632).
- `tools/bootimg.py:93-101` — header minimo per v0/v1/v2, `ValueError` se il file è più corto.
- `tools/bootimg.py:118-133` — helper bounds-check e uso per kernel/ramdisk/second/recovery_dtbo/dtb.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore.
- `git diff --check -- tools/bootimg.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguito; `bootimg.py` non è stato eseguito, quindi i criteri runtime (file troncato a metà sezione → `ValueError`, boot image esistenti ancora parsabili) sono verificati solo per lettura del codice, non provati.

## Dubbi

- Come richiesto, il controllo verifica solo `off + size <= len(data)`, non che la fine allineata della sezione stia nel file: un'ultima sezione completa ma senza padding di pagina viene accettata. Per contro, una sezione size 0 dopo una sezione la cui fine allineata supera EOF solleva comunque: è la lettura letterale del controllo richiesto.
- `header_version > 2` in `parse` è ancora trattato come v2 (header minimo 1660); il rifiuto di queste versioni è nel pack (fix M3/B2), non toccato qui.
- L'eventuale `recovery_dtbo_offset` dichiarato resta ignorato come prima: il bounds-check usa l'offset sequenziale.
