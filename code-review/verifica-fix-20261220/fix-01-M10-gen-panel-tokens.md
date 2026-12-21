# Fix 01-M10 — token non esadecimali e overflow nelle sequenze panel

## Modifica fatta

In `to_bytes_hex` un token di `<...>` che non corrisponde a `0x[0-9a-fA-F]+` non viene più saltato con un warning e `continue`: al primo token non valido viene sollevata una `ValueError`, quindi non può essere restituita una sequenza parziale. Lo stesso vale per un valore oltre `0xffffffff`, che viene rifiutato esplicitamente prima di `int.to_bytes(4, 'big')`.

`main()` chiama `to_bytes_hex` dentro un `try`/`except ValueError` e termina con `sys.exit` e messaggio su stderr. L'unica apertura in scrittura dell'output è alla riga 300, dopo che tutto il corpo è stato parsato: in caso di errore il generatore esce con codice diverso da zero senza aprire, creare o troncare il file di output. Per i token validi restano invariati il match `0x`, la conversione `int(..., 16)`, l'espansione big-endian in 4 byte e la formattazione; anche il ramo `[...]` è invariato.

## File:righe toccati

- `tools/gen-panel-dts.py:155-162` — validazione del token e range a 32 bit con `ValueError`.
- `tools/gen-panel-dts.py:223-227` — cattura di `ValueError` attorno alla sola chiamata di parsing e uscita con errore.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/gen-panel-dts.py` — nessun errore di sintassi.
- `git diff --check -- tools/gen-panel-dts.py` — nessun problema di whitespace.
- Verifica statica del flusso: l'unico `open(..., "w")` del file è alla riga 300, dopo il loop di `parse_props`; il `sys.exit` alla riga 227 viene raggiunto prima di tale apertura. Nessuna chiamata a `to_bytes_hex` restituisce un risultato parziale su errore.
- Il generatore non è stato eseguito e non sono stati eseguiti build o script del progetto, come da vincolo: il caso end-to-end non è stato provato con un'esecuzione reale.

## Dubbi

- Nessuno sul finding. Il ramo `[...]` conserva il comportamento preesistente (non usa `to_bytes(4)` e non è stato modificato perché fuori dal finding).
