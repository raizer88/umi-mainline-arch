# Fix 01-M7 — `dtb.parse` valida header e bounds dei blocchi

## Modifica fatta

In `parse(data)` l'header viene letto solo dopo il controllo `len(data) >= 40`; l'unpack `>10I` ora estrae anche `size_strings` e `size_struct`. Dopo il magic vengono rifiutati con `ValueError`: `totalsize < 40`, `totalsize > len(data)`, struttura o stringhe con base sotto l'header o con `off + size > totalsize`, e struttura non allineata a 4 byte o di lunghezza non multipla di 4. Il blocco stringhe non è più `data[off_strings:]` ma uno slice limitato a `off_strings + size_strings`.

Il loop dei token è limitato a `off_struct + size_struct`; token, nome del nodo, header della proprietà, valore e nome nella string table vengono letti/cercati solo dentro il rispettivo blocco. Solleva `ValueError` anche per `nameoff` fuori dal blocco stringhe o senza NUL entro il blocco, token o header troncati/malformati, nodi/proprietà fuori dalla struttura, `FDT_END` prematuro o mancante a struttura esaurita, nodi non chiusi e assenza di nodi radice. Così gli `unpack_from` e le ricerche del parser sono coperti dai controlli e non emergono più `struct.error`, `ValueError` di `bytes.index` non contestualizzati o `AttributeError` su `cur=None` per i blob corrotti. Per i DTB validi restano lo stesso albero e lo stesso ritorno `(root, totalsize)`.

Nel `main()` l'esecuzione del sottocomando è in `try/except ValueError`: la CLI stampa `错误：<messaggio>` ed esce con codice 1 al posto del traceback. `tools/dtb-analyze.py` usa ancora `parse` e già racchiude la chiamata in un `try/except Exception` con `sys.exit`; non è stato modificato.

## File:righe toccati

- `tools/dtb.py:53-69` — controllo dei 40 byte di header, unpack di `size_strings`/`size_struct`, validazione di `totalsize` e dei bounds di struttura e stringhe; slice delle stringhe limitato.
- `tools/dtb.py:73-130` — loop limitato a `off_struct + size_struct`; bounds su token, nome nodo, proprietà, valore e `nameoff`; `ValueError` per strutture corrotte; richiesta di `FDT_END` e radice.
- `tools/dtb.py:274-277` — il `main()` converte il `ValueError` della CLI in messaggio su `sys.exit`.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/dtb.py` — nessun errore (solo verifica di sintassi).
- `git diff --check -- tools/dtb.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti; `dtb.py` non è stato eseguito e non ho trovato file `.dtb`/`.dtbo` nel working tree sui quali provare i parser. I criteri runtime (blob troncato/corrotto → `ValueError`/messaggio, DTB sani invariati) sono quindi verificati per lettura del codice, non con un test.

## Dubbi

- Il multiplo di 4 è richiesto per `off_struct` e `size_struct`, che sono il flusso di token; non per `size_strings` né per l'allineamento di `off_strings`, perché la ricerca del NUL è byte per byte e non ne ha bisogno (in `dtc` il blocco stringhe può avere lunghezza non multipla di 4). Se si volesse applicare l'allineamento della specifica anche a `off_strings` sarebbe un controllo in più, qui non necessario per i bounds.
- `totalsize` minore del file resta accettato (vincolo richiesto `<= len(data)`); `cmd_check` continua a segnalare la differenza tra `totalsize` e `len(data)`. Il rifiuto di `FDT_END` mancante o di nodi non chiusi è più severo del solo bounds, ma coherente con un blob corrotto e con il DTB valido che chiude sempre con `FDT_END`.
