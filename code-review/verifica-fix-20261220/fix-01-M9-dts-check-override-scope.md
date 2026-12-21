# Fix 01-M9 — scope corretti per override e nodi aperti/chiusi sulla stessa riga

## Modifica fatta

Nel controllo dei duplicati di `check_file` non ci sono più condizioni speciali basate sui caratteri iniziali della riga (`&` con `{` → `append` e `continue`). Dopo aver eventualmente registrato il nodo corrente nello scope del genitore, ogni `{` apre uno scope e ogni `}` lo chiude, seguendo l'ordine delle graffe presente sulla riga. Il nuovo helper `braces_outside_strings` restituisce solo le graffe fuori dalle stringhe tra doppi apici (con gestione di `\"` e `\\`); i commenti sono già rimossi da `strip_comments`.

Di conseguenza `&foo { status = "okay"; };` fa push e pop sulla stessa riga, `ldo0 { ... };` non lascia lo scope aperto, e un override su più righe apre uno scope che viene chiuso dalla sua `}`. Il nodo viene registrato nello scope del genitore prima del push, quindi i duplicati fratelli successivi vengono ancora segnalati. I controlli su label, include, `delete-node`, bilancio delle parentesi e `status` non sono stati modificati.

## File:righe toccati

- `tools/dts-check.py:53-69` — nuovo helper `braces_outside_strings`.
- `tools/dts-check.py:105-123` — loop del controllo duplicati: rimossi ramo speciale per `&` e `continue`, gestione push/pop per ogni graffa della riga.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/dts-check.py` — nessun errore (solo verifica di sintassi).
- `git diff --check -- tools/dts-check.py` — nessun problema di whitespace.
- Riproduzione statica ad hoc delle stesse regole su casi sintetici, senza eseguire il tool: override inline seguito da due `bar` → segnalato il secondo; due `ldo0` inline → segnalato il secondo; override multiline → segnalato il secondo duplicato; stack finale 1 in tutti i casi.
- Scansione statica ad hoc di tutti i 9 file in `dts/`: 0 duplicati segnalati sia prima sia dopo la modifica; stack finale 1 in tutti i file (i 4 file con nodi inline, prima, lo lasciavano a 10/10/10/224). Nessuna build e nessuno script del progetto eseguiti; il tool non è stato lanciato.

## Dubbi

- Il helper riconosce le stringhe solo tra doppi apici; eventuali graffe in letterali char tra apici singoli verrebbero conteggiate. In `dts/` non è il caso; non ho esteso il parser per restare minimale.
- `strip_comments` non è consapevole delle stringhe (limite preesistente non toccato): un commento simulato dentro una stringa può alterare la riga prima dello scan delle graffe. Non riguarda i file e i casi verificati.
- Più nodi con nome dichiarati sulla stessa riga restano fuori dal riconoscimento di `RE_NODE_OPEN`, che guarda solo l'inizio riga; gli scope sono comunque bilanciati. Il caso del finding (`ldo0` una riga per nodo) è coperto.
