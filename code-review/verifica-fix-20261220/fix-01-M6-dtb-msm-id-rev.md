# Fix 01-M6 — `qcom,msm-id` verificato anche per la revision

## Modifica fatta

Nel ramo generico di `cmd_ids()` dopo il controllo esistente su SoC e lunghezza è stato aggiunto un `elif mid[1] != 0x20001`: stampa un messaggio specifico sulla revision (`!! qcom,msm-id revision 错误：0x%x，应为 0x20001（kona v2.1）`) e imposta `ok = False`, quindi l'uscita è 1. Con `<356 0x20001>` la tupla passa e si mantiene `OK  msm-id = <356 0x20001>`. Il caso senza `qcom,msm-id`, con SoC diverso o con meno di due celle resta sul ramo precedente e non è stato toccato; non c'erano casi speciali già corretti da preservare.

## File:righe toccati

- `tools/dtb.py:145-147` — nuovo `elif` che rifiuta una revision diversa da `0x20001` con messaggio dedicato.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/dtb.py` — nessun errore (verifica di sola sintassi).
- `git diff --check -- tools/dtb.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti; `dtb.py` non è stato eseguito. I criteri runtime (`<356 0x20001>` passa, `<356 0x0>` fallisce con messaggio sulla revision) sono verificati solo per lettura del codice, non provati.

## Dubbi

- Nessun dubbio sul criterio richiesto. Come prima, con più coppie in `qcom,msm-id` viene controllata solo la prima; il finding chiedeva esclusivamente la revision della tupla attesa e non è stato cambiato altro.
