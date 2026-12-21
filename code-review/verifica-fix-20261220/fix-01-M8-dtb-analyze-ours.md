# Fix 01-M8 — `--ours` richiede root e `__symbols__` non vuoto

## Modifica fatta

Nel ramo `if a.ours:` la ricerca di `__symbols__` e la costruzione di `ours` sono state spostate dentro il `try/except` già presente. Prima di accedere a `root.children` viene controllato che `root` non sia `None`; poi si richiede un nodo `__symbols__` con `props` non vuoto. In entrambi i casi la CLI esce con `sys.exit` (codice non zero) e un messaggio esplicito sul file `--ours` e sul confronto label impossibile. Senza `--ours` il ramo resta invariato.

## File:righe toccati

- `tools/dtb-analyze.py:132-139` — controlli espliciti su root e nodo `__symbols__`/props, assegnazione di `ours` dentro il `try` già gestito.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/dtb-analyze.py` — nessun errore (solo verifica di sintassi).
- `git diff --check -- tools/dtb-analyze.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti; il criterio runtime (assenza di root o di `__symbols__` non vuoto → errore ed exit non zero; `--ours` normale invariato) è verificato per lettura del codice, non con un test.

## Dubbi

- Nessun dubbio sulla modifica richiesta. Il messaggio distingue la radice mancante dal nodo `__symbols__` mancante o vuoto; `SystemExit` non è intercettato dal `except Exception`, quindi i messaggi escono direttamente con codice 1.
