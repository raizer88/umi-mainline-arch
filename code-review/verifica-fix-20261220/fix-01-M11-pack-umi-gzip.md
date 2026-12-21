# Fix 01-M4 — `pack-umi.py`: `d.eof` e `unused_data` del kernel gzip

## Modifica fatta

Estratta `gunzip_kernel(blob)`: decompone il primo membro gzip con `zlib.decompressobj(16 + zlib.MAX_WBITS)`, fa `decompress` + `flush` e, se `not d.eof`, solleva `ValueError("gzip 流被截断（未到 Z_STREAM_END）")`; solo a stream concluso restituisce `(img, d.unused_data)`. `check_kernel_payload()` la usa: un gzip troncato finisce in `problems` → `fatal` → exit 3 (stesso messaggio `... 是 gzip 但解压失败：gzip 流被截断...` del ramo gzip). Il magic `ARM\x64` a offset 56 viene controllato solo dopo il `d.eof`.

Se `d.unused_data` non è vuoto, `check_appended_fdt(tail)` lo valida con magic `FDT_MAGIC` e `totalsize` big-endian (offset 4) con `8 <= totalsize <= len(tail)`; altrimenti aggiunge un problema. Con `unused_data` vuoto (kernel gzip semplice) il comportamento è invariato.

Scelta per il doppio DTB in `v0-append`: **rifiutare**, non riusare il FDT già accodato. Se il kernel gzip valido ha già `unused_data` non vuoto, `main()` aggiunge un `fatal` e non scrive nulla (exit 3), invece di accodare un secondo `dtb` o di scegliere silenziosamente quello interno. Il riuso avrebbe ignorato l'eventuale `--dtb` passato esplicitamente e reso ambiguo quale DTB finisce nell'immagine; il rifiuto è più semplice e dice all'utente di passare `Image.gz` o di spogliare il kernel. Con `--force` il controllo resta superabile come gli altri `fatal` (semantica esistente).

## File:righe toccati

- `tools/pack-umi.py:79-86` — `check_kernel_payload()` usa `gunzip_kernel()` e valida `tail`.
- `tools/pack-umi.py:105-128` — nuove `gunzip_kernel()` (controllo `d.eof`) e `check_appended_fdt()` (magic + totalsize).
- `tools/pack-umi.py:161-171` — in `v0-append`, kernel con `unused_data` già presente → `fatal`, nessun doppio FDT.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/pack-umi.py` — nessun errore (solo sintassi).
- `git diff --check -- tools/pack-umi.py` — nessun problema di whitespace.
- Nessuna build e nessuno script del progetto eseguiti (vietato dal turno): i criteri runtime (kernel troncato → exit non-zero; `Image.gz-dtb` con `--dtb-mode v0-append` → exit 3 senza output) sono verificati per lettura del codice, non provati eseguendolo.

## Dubbi

- La condizione di rifiuto del doppio FDT vale quando `check_kernel_payload()` non ha già trovato errori (`not fatal`); un tail non-FDT è già un problema a sé. Con `--force` il rifiuto è aggirabile e si può ancora produrre il doppio FDT: non è un `return` incondizionato.
- `check_appended_fdt()` segue il criterio richiesto (`totalsize <= len`): un tail più lungo del `totalsize` (es. due FDT validi uno dietro l'altro, o padding) passa. Un controllo `totalsize == len` sarebbe più stretto, ma non richiesto.
- Un kernel gzip con qualunque dato non-FDT dopo il flusso ora viene rifiutato (prima veniva ignorato): è voluto dal finding; i kernel gzip semplici non hanno `unused_data` e restano identici.
- In modalità `v2` un kernel che porta già un FDT in coda ora viene accettato solo se il tail è un FDT valido, ma non viene spogliato: il boot avrebbe sia il FDT accodato sia il segmento dtb. Non è il caso del finding (solo `v0-append`) e non è stato toccato.
