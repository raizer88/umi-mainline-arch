# Fix 01-M3 — `--header-version` validato e coerente col template

## Modifica fatta

`BootImg.pack` ora rifiuta con `ValueError` un `header_version` fuori da `{0, 1, 2}` prima di costruire l'header o il body. In `cmd_pack`, lo stesso intervallo viene controllato subito per `--header-version` esplicito: in caso contrario stampa un messaggio chiaro e restituisce 2, senza traceback e senza leggere template o payload.

Con `--template`, un `--header-version` esplicito diverso da `t.header_version` viene rifiutato con messaggio esplicito e ritorno 2; senza `--header-version` esplicito, `b.header_version` eredita semplicemente `t.header_version`. Il precedente `max(...)` silenzioso è stato rimosso; il bump a v2 per `--dtb` è rimasto nel ramo successivo e scatta solo quando non c'è una versione esplicita. Il caso template v0/v1 con `--append-dtb` non passa da quel bump e conserva quindi la versione ereditata.

## File:righe toccati

- `tools/bootimg.py:214-215` — guardia `ValueError` in `BootImg.pack` per `header_version` fuori da `{0, 1, 2}`.
- `tools/bootimg.py:307-310` — validazione di `--header-version` in `cmd_pack`, con ritorno 2.
- `tools/bootimg.py:315-319` — rifiuto del mismatch con `t.header_version` e ereditarietà del template al posto di `max`.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore.
- `git diff --check -- tools/bootimg.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguito; `bootimg.py` non è stato eseguito, quindi i criteri runtime (template v2 + `--header-version 0` fallisce, `--header-version 5` fallisce, pack v2 normale funziona) non sono stati provati eseguendo il tool.

## Dubbi

- Il rifiuto del mismatch è volutamente più stretto del vecchio `max`: con un template v0/v1 anche un `--header-version 2` esplicito viene rifiutato; il bump a v2 resta possibile solo omettendo l'opzione e passando `--dtb` (oppure usando `--append-dtb` per restare in v0/v1). È quanto richiesto dal finding.
- La verifica runtime resta non eseguita per vincolo di turno.
