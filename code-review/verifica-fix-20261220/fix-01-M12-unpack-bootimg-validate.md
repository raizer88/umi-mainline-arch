# Fix 01-M12 — `unpack-bootimg.py` valida `page_size` e i limiti di header/sezioni

## Modifica fatta

In `tools/unpack-bootimg.py` l'header base deve avere almeno 1632 byte; letto `header_version` a offset 40, l'header deve avere la lunghezza minima per versione (v1 1648, v2 1660; versioni >2 trattate come v2, come `BootImg.parse`). `page_size` non usa più `or 2048`: deve essere >= 2048 e potenza di due, e il file deve avere almeno `page` byte.

Per v1/v2 vengono letti `recovery_dtbo_size`/`recovery_dtbo_offset`/`header_size` e `dtb_size`/`dtb_addr`; `header_size` deve stare fra header minimo e `page`, e se `recovery_dtbo_size > 0` l'offset dichiarato deve essere >= `page` e restare nel file. Prima di qualunque scrittura un loop attraversa kernel, ramdisk, second, recovery_dtbo (v1+) e dtb (v2) usando gli offset sequenziali allineati a pagina: per ogni sezione controlla `off < page or off + align(size, page) > len(d)` ed esce con messaggio che nomina la sezione. Solo dopo questi controlli gli slice (solo kernel e ramdisk, come prima) vengono ricavati e scritti.

## File:righe toccati

- `tools/unpack-bootimg.py:17-30` — header base/esteso troncato, `page_size` >= 2048 e potenza di due, `len(d) >= page`.
- `tools/unpack-bootimg.py:34-65` — lettura campi v1/v2, controlli `header_size` e `recovery_dtbo_offset`, bounds check di tutte le sezioni con fine allineata; rimosse le vecchie slicer dirette.
- `tools/unpack-bootimg.py:67-76` — restano i confronti espliciti di lunghezza (ridondanti ma con messaggio specifico); `os.makedirs` e la scrittura di `kernel.bin`/`ramdisk.bin` sono invariati e sempre dopo i controlli.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/unpack-bootimg.py` — nessun errore.
- `git diff --check -- tools/unpack-bootimg.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti (vietato dal turno): i criteri runtime (40 byte con magic, `page=0`/`page=3` → errore; boot image troncata a una sezione → errore; immagine valida → stessi `kernel.bin`/`ramdisk.bin`) sono verificati per lettura del codice, non provati eseguendolo.

## Dubbi

- Il controllo della fine allineata è più stretto di `BootImg.parse` (che guarda solo `off + size <= len(data)`): un'ultima sezione completa ma senza il padding di pagina ora viene rifiutata. Per `mkbootimg`/`bootimg.py pack` il padding c'è sempre; se un'immagine valida "minimale" lo omette, viene rifiutata.
- `header_size` viene validato solo come range (header minimo..page), non come valore esatto 1648/1660: un `header_size` esplicito 0 o > page viene rifiutato, uno intermedio viene accettato.
- `recovery_dtbo_offset` dichiarato viene controllato solo se `recovery_dtbo_size > 0` e solo per i limiti; non richiedo che coincida con l'offset sequenziale usato per il layout (come fa `BootImg.parse`, che ignora quel campo). La sezione recovery_dtbo/dtb non viene estratta (estrazione v2 completa è il finding BASSA distinto, non toccato).
- `header_version > 2` resta trattato come v2 anche qui, coerentemente con `BootImg.parse`; non ho aggiunto un rifiuto delle versioni >2, fuori dal perimetro di questo finding.
