# Fix 04-M7 (F11) — `dtb-only.sh` si ferma se manca un DTS e non compila la copia vecchia

## Modifica fatta

Nel ciclo di sincronizzazione `dts/` → `$TREE/arch/arm64/boot/dts/qcom/` di `scripts/dtb-only.sh` la copia condizionata `[ -f "$WS/dts/$f" ] && cp ...` è stata divisa in due comandi: la guardia `[ -f "$WS/dts/$f" ] || { echo "!! 缺少 DTS 源文件: $WS/dts/$f" >&2; exit 1; }` e poi `cp -f "$WS/dts/$f" "$D/$f" || exit 1`. Con un file di `dts/` mancante lo script scrive su stderr il percorso mancante ed esce 1 prima di `mkdir`/cpp/dtc, invece di proseguire e stampare `OK`; il caso normale esegue le stesse copie e lo stesso ciclo di compilazione. La guardia e il messaggio seguono `scripts/build.sh:67` (qui con `>&2`, come gli altri errori di `dtb-only.sh`).

Ho corretto anche i rimandi del commento introdotto dal diff: `prepare-tree.sh:49` → `prepare-tree.sh:79` (ciclo `for d in ...` con i tre DTB), `build.sh:252` → `build.sh:222` (lo stesso elenco), `BUILD.md` → `BUILD.md:44` («tre DTB»).

## File:righe toccati

- `scripts/dtb-only.sh:22` — guardia esplicita sul sorgente mancante, messaggio su stderr ed `exit 1`.
- `scripts/dtb-only.sh:23` — `cp -f` su una riga propria, con `|| exit 1`.
- `scripts/dtb-only.sh:15` — riferimenti di riga corretti nel commento.

Nessun altro file toccato; creato solo questo.

## Controlli eseguiti

- `git diff --check -- scripts/dtb-only.sh` — pulito.
- `git diff` riletto: l'unico ciclo di copia DTS dello script è quello a `:21-24`; non ce ne sono altri. Verificati i riferimenti: `scripts/prepare-tree.sh:79` è `for d in sm8250-xiaomi-umi sm8250-xiaomi-umi-plus sm8250-xiaomi-umi-wifi`, `scripts/build.sh:222` è lo stesso ciclo, `docs/BUILD.md:44` parla di «tre DTB».
- Verifica statica della semantica POSIX: con `[ -f ... ]` falso entra il ramo `|| { ...; exit 1; }` (non dipende da `set -e`); con sorgente presente `cp -f` è un comando semplice e `|| exit 1` copre il fallimento. Il ciclo compila poi gli stessi tre DTB di prima.
- `sh -n`/`bash -n` non riusciti: WSL dà `E_ACCESSDENIED`, Git Bash `couldn't create signal pipe, Win32 error 5`. Nessuna build e nessuno script del progetto eseguito; comportamento runtime non provato.

## Dubbi

- Il messaggio è in cinese come quello di `build.sh:67` e gli altri errori di `dtb-only.sh`; il finding lo indicava come `!! manca ...`. Il criterio (messaggio + exit 1) resta rispettato.
- `cp -f ... || exit 1` non aggiunge un messaggio proprio: `cp` stampa già l'errore su stderr e non era richiesto dal finding.
