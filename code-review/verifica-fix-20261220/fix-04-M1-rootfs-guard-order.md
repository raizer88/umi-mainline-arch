# Fix 04-M1 — il guardia `mountpoint` precede la distruzione di `$OUT`

## Modifica fatta

In entrambi gli script il blocco `if mountpoint -q "$MNT"; then ... exit 1; fi` è stato spostato subito dopo l'assegnazione di `MNT`, all'inizio della logica operativa: prima del controllo di `$TAR`/`$BB`, prima di `mkdir -p "$(dirname "$OUT")"`, `rm`, `truncate` e `mkfs.ext4`. Messaggio ed exit code 1 sono rimasti identici. Il vecchio blocco è stato rimosso dalla sua posizione; `mkdir -p "$MNT"` resta al suo posto prima di `mount -o loop`. Con `$MNT` montato lo script esce 1 senza toccare `$OUT`; senza mount il flusso successivo è invariato.

## File:righe toccati

- `scripts/mk-arch-rootfs.sh:29-32` — nuovo controllo anticipato; il vecchio blocco (ex `:51-54`) è stato rimosso.
- `scripts/mk-mini-rootfs.sh:21-24` — nuovo controllo anticipato; il vecchio blocco (ex `:33-36`) è stato rimosso.

## Controlli eseguiti

- `git diff --check -- scripts/mk-arch-rootfs.sh scripts/mk-mini-rootfs.sh` — nessun errore.
- `git diff` riletto: in entrambi i file il controllo compare prima di `rm`/`truncate`/`mkfs`/`mkdir -p "$(dirname "$OUT")"`.
- Nessuna build e nessuno script del progetto eseguito; il comportamento a runtime (mount reale) non è stato provato.

## Dubbi

- Il controllo ora precede anche la validazione di `$TAR` / `$BB`: con `$MNT` montato e input mancante vince il messaggio del mount, con exit 1 uguale. Coerente con "idealmente prima di qualsiasi operazione su $OUT".
