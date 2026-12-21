# Fix A6 — chiavi apk nel root temporaneo di fetch-busybox

## Modifica fatta

In `scripts/fetch-busybox.sh`, dentro `fetch()` (l'unico punto che chiama `apk add`), prima di
`apk add`:

- se `/etc/apk/keys` non è una directory, lo script scrive un errore chiaro su stderr
  (`/etc/apk/keys 不存在，无法验证仓库签名`, cioè le chiavi non esistono e la firma non si può
  verificare) e ritorna 1;
- crea `/tmp/armroot/etc/apk/keys` e ci copia le chiavi dell'host con
  `cp -a /etc/apk/keys/. /tmp/armroot/etc/apk/keys/`; un errore di `mkdir` o `cp` produce un
  messaggio su stderr e `return 1`;
- solo dopo esegue `apk add --root /tmp/armroot ...`; la verifica delle firme e il fail-fast
  restano invariati e il flag `--allow-untrusted` non compare più nel file (l'ho tolto anche dal
  commento, riformulato).

La preparazione sta dentro `fetch()`, quindi vale per entrambe le chiamate: `fetch busybox-static`
(riga 37) e il fallback `fetch musl busybox` (riga 44). Non ho usato `--keys-dir /etc/apk/keys`:
la copia nel root è l'alternativa richiesta dal finding e non dipende dal supporto dell'opzione
nella versione di apk dell'host.

## File:righe toccati

- `scripts/fetch-busybox.sh:14` — commento riformulato senza il nome del flag.
- `scripts/fetch-busybox.sh:16-25` — guardia su `/etc/apk/keys`, creazione di
  `/tmp/armroot/etc/apk/keys`, copia delle chiavi ed errori espliciti prima di `apk add`.
- `scripts/fetch-busybox.sh:26-31` — `apk add` (righe spostate, comando invariato).

## Controlli eseguiti

- Rilettura completa dello script dopo la modifica.
- `grep` sul file: `--allow-untrusted` non compare; chiavi copiate prima di `apk add`.
- `git diff --check -- scripts/fetch-busybox.sh` → exit 0.
- Tentato `sh -n scripts/fetch-busybox.sh` con `C:\Program Files\Git\bin\sh.exe`: fallisce
  nell'ambiente con `couldn't create signal pipe, Win32 error 5` (exit code
  `-1073741502`), quindi la sintassi non è stata verificata con una shell; l'ho controllata a
  occhio.
- WSL non è accessibile dalla sandbox: nessuna prova runtime di `apk add --root /tmp/armroot`
  sull'host Alpine, nessuna verifica dal vivo che le chiavi copiate bastino per l'indice, nessuna
  build e nessuno script del progetto eseguito.

## Dubbi

- Il finding presuppone che `/etc/apk/keys` esista sull'host Alpine/WSL `umi`; in questa sessione
  non ho potuto verificarlo. Se manca, lo script ora si ferma subito con un errore esplicito
  invece di tentare `apk add`.
- `set -e` può essere sospeso per l'intera funzione quando `fetch` è chiamata in un contesto `if`
  (come avviene qui): per questo la guardia e `mkdir`/`cp` usano `||`/`return 1` espliciti e non
  lasciano passare `apk add` se chiavi o copia falliscono. Se `/etc/apk/keys` esiste ma è vuota,
  `cp` riesce e sarà `apk add` a fallire per firma non verificabile, sempre con errore e
  fail-fast.
- La copia viene rifatta a ogni `fetch`; sul fallback `cp -a` sovrascrive le stesse chiavi nel
  root parzialmente popolato, che è il comportamento voluto.
