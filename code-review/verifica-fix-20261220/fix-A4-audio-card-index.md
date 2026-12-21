# Fix A4 — indice della scheda audio da `/proc/asound/cards`

## Modifica fatta

Nella ricerca di `CARD` la regex ora estrae l'indice della riga il cui campo driver, dopo `]:`, è esattamente `sm8250` (seguito da spazi e `-`), invece di cercarlo tra `[...]` dell'id scheda. L'id resta `X10`. La variabile `CARD` continua a vincere quando è già impostata; se la ricerca non produce nulla resta invariato il messaggio di errore con `exit 1`.

Regex usata (sostituisce la precedente, stessa forma `sed`):

```sh
CARD=$(sed -n 's/^[[:space:]]*\([0-9]\{1,\}\)[[:space:]]*\[[^]]*\]:[[:space:]]*sm8250[[:space:]]*-.*/\1/p' \
	/proc/asound/cards 2>/dev/null | head -1)
```

## File:righe toccati

- `deploy/umi-audio-init.sh:93` — sostituita la regex di estrazione dell'indice. Invariati riga 92 (condizione sull'override `CARD`), 94 (lettura di `/proc/asound/cards` e `head -1`) e 96–99 (errore esplicito se `CARD` è vuota).

## Controlli eseguiti

- Regex provata localmente con `printf ... | sed -n ... | head -1` (Git Bash/MSYS, `LC_ALL=C`):
  - ` 0 [X10                     ]: sm8250 - Xiaomi Mi 10` → `0`;
  - ` 1 [X10                     ]: snd-hda-intel - HDA Intel PCH` → vuoto;
  - ` 2 [sm8250                   ]: snd-hda-intel - HDA Intel PCH` → vuoto (id scheda, non driver);
  - ` 3 [X10                     ]: snd_soc_sm8250 - Xiaomi Mi 10` → vuoto (driver diverso);
  - due righe con driver `sm8250` (indici `0` e `12`) → `0` (come da `head -1`).
  - Con output vuoto la condizione `[ -z "$CARD" ]` resta quella originale e porta al messaggio «sm8250 card present but its index is unreadable; giving up» + `exit 1`.
- `sh -n deploy/umi-audio-init.sh` → exit 0.
- `git diff --check -- deploy/umi-audio-init.sh` → exit 0; diff letto per confermare che la modifica rispetto al working tree riguarda solo la riga 93.
- Non sono stati eseguiti build, script del progetto né test sul dispositivo; il percorso reale `/proc/asound/cards` non è stato verificato dal vivo.

## Dubbi

- La regex assume il formato dato dal finding, con driver `sm8250` seguito da spazi e `-` dopo `]:`. Un formato diverso (es. driver con suffisso) non verrebbe catturato: `CARD` resterebbe vuota e lo script fallirebbe con il messaggio esplicito, senza scegliere una scheda a caso. Nessun dubbio sulla riga esemplificata nel finding.
