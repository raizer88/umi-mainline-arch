# 01 — Modello effettivo di dsh nel profilo `headless`

Data della verifica: 09/12/2026 (orologio della macchina).
Contesto: processo dsh headless che lancia il relay; l'ambiente del processo riporta
`DSH_PROFILE=headless` e `DSH_PROFILE_DIR=C:\Users\panza\.dsh\profiles\headless`.

Nessuna modifica al codice del repository: l'unico file scritto è questo report.

## 1. Patch home (`%USERPROFILE%\.dsh\cordis.patch.yml`)

Comando: `Test-Path "$env:USERPROFILE\.dsh\cordis.patch.yml"` → `False`.

**Esito: assente.** Non esiste un patch layer a livello di home: la configurazione
deriva interamente dal profilo.

(Nota informativa, non richiesta dal passo: esiste invece il patch del profilo
`C:\Users\panza\.dsh\profiles\headless\cordis.patch.yml`, 2496 byte, che contiene
la patch `agent-default-model` con `provider: commandcode-zdr` e
`model: deepseek/deepseek-v4.1-flash`, oltre alle route `commandcode` e
`commandcode-zdr` in `llm-pi-ai`.)

## 2. Esito di `dsh --profile headless --dump-config`

Comando eseguito:

```powershell
& "C:\Users\panza\AppData\Local\Programs\DeepSeek Harness\resources\runtime\cli\bin\dsh.cmd" --profile headless --dump-config > "$env:TEMP\dsh-h.yml"
```

**Esito: NON ESEGUIBILE sul profilo reale** — exit code 1, file `%TEMP%\dsh-h.yml` di 0 byte,
sul file di errore:

```
Error: EPERM: operation not permitted, open 'C:\Users\panza\.dsh\profiles\headless\cordis.yml'
    at writeFileSync (node:fs:2482:20)
    at prepareProfile (...\dsh\lib\profile-boot-QhDEDXsF.js:221:2)
    at runDumpConfig (...\dsh\lib\dump-config-CKGOvlAq.js:25:17)
```

Causa: la sandbox della sessione è `workspace-write` e il comando, per preparare il profilo,
tenta di scrivere `C:\Users\panza\.dsh\profiles\headless\cordis.yml`, fuori dal workspace;
le approvazioni sono disabilitate in questa sessione, quindi non è stato possibile elevare.

Per non fermarsi a un "non verificabile" ho ripetuto **lo stesso comando** con
`DSH_HOME` puntato a una copia del profilo in una directory temporanea (copia di sola lettura
dei file del profilo, nessuna modifica all'originale):

- copia: `%TEMP%\dsh-E7jUAR\dsh-home-probe-e075c28a\profiles\headless\`
- comando: stessa CLI, `--profile headless --dump-config > <copia>\dsh-h.yml`
- esito: **exit code 0**, dump di 29046 byte in
  `%TEMP%\dsh-E7jUAR\dsh-home-probe-e075c28a\dsh-h.yml`

Avvisi su stderr (non bloccanti): `patch: entry "ui-settings-account" not found`,
`"ui-chat" not found`, `"ui-settings" not found`, `"ui-theme" not found` — sono le voci UI
del patch, che il bundle `dsh-headless` non carica.

Righe attorno a `agent-default-model` nel dump (righe 53-59):

```
# == @deepseek-ai/dsh-base, patched by ...\profiles\headless\cordis.patch.yml
- id: agent-default-model
  name: '@deepseek-ai/dsh-agent-default-model'
  config:
    provider: commandcode-zdr
    model: deepseek/deepseek-v4.1-flash
# == @deepseek-ai/dsh-base
```

Il dump conferma anche la route in `llm-pi-ai` (righe 85-113): provider `commandcode-zdr`,
`apiKeyEnv: COMMANDCODE_API_KEY`, `x-cmd-zdr: '1'`, baseURL
`https://api.commandcode.ai/provider/v1`, modello `deepseek/deepseek-v4.1-flash`.

## 3. Riga del log di sessione

File più recenti in `C:\Users\panza\.dsh\sessions`: il più recente è

```
C:\Users\panza\.dsh\sessions\--C-dev-relay-demo-umi-mainline-arch--\session-659c7292-d39e-4cc2-995c-2e5914882d9f\session.v4.jsonl.zstd
```

È il file della sessione corrente (`DSH_SESSION_ID=session-659c7292-...`), quindi descrive
proprio il processo headless in esame. Il file è JSONL compresso zstd a frame multipli;
l'ho decompresso in memoria con il Node 24 del runtime dsh (`zlib.zstdDecompressSync` per
ogni frame, 55 frame, 107 righe). La **prima** riga che contiene sia `provider` sia `model`
è la riga 15, di tipo `request/header` (header di una richiesta al modello), riportata
testualmente nella sua parte iniziale:

```
{"type":"request/header","seq":13,"time":1796822946781,"data":{"header":{"config":{"provider":"commandcode-zdr","model":"deepseek/deepseek-v4.1-flash"},"tools":[{"name":"create_goal",...
```

Campi di supporto dalla stessa sessione:

```
request/context  -> {"provider":"commandcode-zdr","model":"deepseek/deepseek-v4.1-flash","contextWindow":1000000}
assistant/message -> source {"kind":"model","provider":"commandcode-zdr","model":"deepseek/deepseek-v4.1-flash"}
replayState.response.responseModel = deepseek-v4.1-flash-dedicated
```

Nota: la riga 6 contiene `provider`/`model` solo perché è l'eco del testo di questo incarico;
la prima riga realmente strutturale è la 15 (`request/header`).

## Conclusioni

Le tre fonti indipendenti concordano:

- patch del profilo `headless` → `commandcode-zdr` / `deepseek/deepseek-v4.1-flash`;
- dump config ricostruito → `agent-default-model` = `commandcode-zdr` / `deepseek/deepseek-v4.1-flash`;
- log della sessione headless corrente → `request/header.config` = `commandcode-zdr` / `deepseek/deepseek-v4.1-flash`.

Resta aperto solo il punto 2 nella sua forma letterale (dump sul `DSH_HOME` reale), bloccato
dall'EPERM della sandbox; il contenuto è stato comunque verificato su una copia identica del profilo.

MODELLO EFFETTIVO: commandcode-zdr / deepseek/deepseek-v4.1-flash
