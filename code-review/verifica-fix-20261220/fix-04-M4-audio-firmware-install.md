# Fix 04-M4 — gli `install` dell'audio firmware non ingoiano più l'errore e l'umount è in un trap

## Modifica fatta

In `deploy/install-audio-firmware.sh` ho aggiunto `cleanup()` e `trap cleanup EXIT` subito dopo il controllo del blocco e prima di `mkdir`/`mount`: `cleanup` esegue `umount` solo se `mountpoint -q "$MNT"` è vero, con errori soppressi come già faceva l'umount finale. Ogni uscita per errore dopo il mount passa ora dal trap; l'`umount` esplicito in fondo è rimasto e sul percorso felice trova il mountpoint già smontato.

Nel primo ciclo `install` è ora la condizione negata di un `if`: se fallisce si scrivono su stderr il percorso e la destinazione e si esce 1; `n=$((n + 1))` è dopo l'`if`, quindi conta solo i file installati davvero. Nel secondo ciclo `[ -f ... ] && install ...` è diventato `[ -f ... ] || continue` più lo stesso `if ! install ...; then ... exit 1; fi`: i due `.jsn` restano facoltativi, ma se esistono e l'`install` fallisce lo script si ferma.

Gli `echo` finali e `ls -l "$FW" | head -5` sono rimasti invariati: si raggiungono solo dopo che tutti gli `install` sono riusciti, perché qualunque fallimento è già uscito 1. La riga finale `umount "$MNT" 2>/dev/null || true` è rimasta invariata e il trap EXIT non fa un secondo umount se `$MNT` non è più montato.

## File:righe toccati

- `deploy/install-audio-firmware.sh:20-25` — `cleanup()` e `trap cleanup EXIT`.
- `deploy/install-audio-firmware.sh:37-41` — primo ciclo: `if ! install ...; then echo ... >&2; exit 1; fi` e incremento di `n` fuori dall'`if`.
- `deploy/install-audio-firmware.sh:46-50` — secondo ciclo: salto esplicito dei file assenti e uscita 1 se `install` fallisce.
- Invariati e controllati: `deploy/install-audio-firmware.sh:28` (mount), `:53-56` (echo riepilogo, `ls`, umount esplicito). Le modifiche preesistenti del working tree (controllo `adsp.b00` e guardia `[ -f "$f" ]`) sono rimaste.

## Controlli eseguiti

- `git diff --check -- deploy/install-audio-firmware.sh` — pulito; riletti file e diff.
- Verifica statica del percorso d'errore: `if ! install ...` è la condizione di un `if`, quindi il fallimento entra nel ramo `then` e `exit 1` non dipende da `set -e`; l'`exit 1` esplicito fa scattare `trap cleanup EXIT`, che chiama `umount` se `mountpoint -q "$MNT"` è vero. `cleanup` termina 0 (l'`if` senza `else` e l'`|| true`), quindi non altera l'exit code 1.
- Verifica statica del caso felice: ogni `install` riuscito incrementa `n` una volta, i file assenti del secondo ciclo vengono saltati con `|| continue`, e solo alla fine si stampa `installed $n ...`.
- `bash -n`/`sh -n` tentati con Git Bash: falliti prima di leggere lo script (`couldn't create signal pipe, Win32 error 5`); `wsl -d umi -u root -- sh -n ...` → `Wsl/E_ACCESSDENIED`. Nessuna verifica runtime; nessuna build e nessuno script eseguito.

## Dubbi

- Il trap copre solo `EXIT` (uscita normale o `exit 1` dopo il mount): non ho aggiunto gestori per `INT`/`TERM`, come non c'erano. Un'interruzione da segnale o un `SIGKILL` può ancora lasciare `$MNT` montato; non era lo scenario del finding.
- La sintassi e il comportamento non sono stati provati con una shell reale per i limiti della sandbox; la verifica sopra è statica.
