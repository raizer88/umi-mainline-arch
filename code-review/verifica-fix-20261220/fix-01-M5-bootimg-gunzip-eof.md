# Fix 01-M5 — `d.eof` verificato: gzip troncato segnalato in `info` e `unpack`

## Modifica fatta

Aggiunta la funzione unica `gunzip_first(data)`: usa `zlib.decompressobj(16 + zlib.MAX_WBITS)`, esegue `decompress` + `flush` e, se `not d.eof`, solleva `ValueError("gzip troncato")`; solo a stream concluso restituisce `(out, d.unused_data)`. CRC/ISIZE mancanti o stream non concluso non vengono più trattati come successo e `unused_data` non viene letto prima del controllo.

`embedded_dtbs()` ora usa `gunzip_first`; gli errori di decompressione restituiscono ancora `(hits=[], note)` con `note = "gzip 解压失败: ..."` (per il troncamento `gzip 解压失败: gzip troncato`). Lo scan FDT esistente è stato estratto in `scan_dtbs(blob)` per riusarlo. `dump()`/`info`, quando `note` è un errore gzip, stampa `kernel 内嵌 DTB  !! gzip 解压失败: ...` invece di `无`; il caso normale con hit o senza hit resta invariato.

`cmd_unpack()` ora decompone il kernel gzip con `gunzip_first` prima di creare la directory e scrivere i segmenti; su errore stampa `!! kernel gzip 解压失败: <errore>` su `sys.stderr` e restituisce 1 (quindi exit code diverso da 0). Il DTB in coda viene cercato con `scan_dtbs(blob)` sullo stesso blob (output + `unused_data`, aggiunto solo dopo stream concluso), senza la vecchia seconda decompressione: gzip valido + DTB in coda produce ancora `kernel-appended.dtb` con lo stesso offset e la stessa lunghezza. Per kernel non gzip `blob` resta `b.kernel` e il comportamento è invariato.

## File:righe toccati

- `tools/bootimg.py:46-57` — nuova `gunzip_first`, con controllo `d.eof` e ritorno di `unused_data` solo a stream concluso.
- `tools/bootimg.py:60-73` — nuova `scan_dtbs`, scan FDT condiviso.
- `tools/bootimg.py:192-213` — `embedded_dtbs` usa `gunzip_first`/`scan_dtbs` e riporta l'errore gzip nella nota.
- `tools/bootimg.py:241-245` — `dump` stampa l'errore gzip esplicito invece di `无`.
- `tools/bootimg.py:322-350` — `cmd_unpack`: validazione con `gunzip_first`, messaggio su stderr e `return 1`, scan unico per il DTB in coda.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore (verifica di sola sintassi).
- `git diff --check -- tools/bootimg.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti; `bootimg.py` non è stato eseguito, quindi i criteri runtime (gzip troncato → `ValueError` in `gunzip_first`/nota in `embedded_dtbs`, stderr + exit 1 in `unpack`; gzip valido + DTB in coda → `kernel-appended.dtb`) sono verificati solo per lettura del codice, non provati.

## Dubbi

- `cmd_unpack` valida il gzip prima di `os.makedirs` e della scrittura dei segmenti: su gzip troncato non lascia file parziali. È una piccola differenza di ordine, voluta.
- `info` stampa l'errore gzip esplicito ma `cmd_info` restituisce ancora 0: il finding richiede il codice diverso da 0 esplicitamente solo per `unpack`.
- Il self-check di `cmd_pack` guarda solo `embedded_dtbs()[0]` e ignora `note`: un `pack` con kernel gzip troncato non viene rifiutato lì. Il finding chiede unpack/info, quindi non è stato toccato.
