# Revisione 09 — Tool di diagnostica immagini, pstore e QR di panic

Repo: `umi-mainline-arch`, sola lettura (nessun build/flash/adb). Scope: i 12 file indicati nella card. Doc incrociate: `docs/notes/LOG-EXTRACTION.md`, `docs/RUNBOOK.md`, `docs/FIELD-REPORT.md`, `docs/CPU-FREQ.md`, `docs/notes/RISK-AUDIT-2.md`.

Sintesi: **2 ALTA, 9 MEDIA, 9 BASSA**. I difetti peggiori sono silenziosi: un decoder QR che fallisce su ~1/4 dei log validi, uno scanner che dichiara "clean" ciò che non ha potuto leggere, e un convertitore sparse che non azzera i blocchi nulli.

## ALTA

- `tools/decode-panic-qr.py:98` — **Candidati del gruppo di coda sbagliati.** `(k+1)//3` non è `ceil(k/3)`: per 1/2/3/4 cifre produce {1,2,3,4} {5,6,7} {8,9,10} {11,12,13} invece di {1,2,3} {4,5,6} {7,8,9} {10,11,12} (il docstring a riga 67 dichiara la regola giusta, il codice no). Mancano k=4, 7, 10: siccome k = (8·len_compressa) mod 13, circa il **23% dei QR validi è indecodificabile** e lo strumento risponde "non è un QR drm_panic". Fix: tabella esplicita per numero di cifre, es. `{1:(1,2,3), 2:(4,5,6), 3:(7,8,9), 4:(10,11,12)}` (k=13 solo da gruppo pieno, riga 95).
- `tools/raw2sparse.py:75-95` — **Blocchi zero emessi come DONT_CARE (0xCAC3), che in flash viene saltato, non azzerato.** Se la partizione destinazione non è stata prima cancellata (nessun `erase` è prescritto da docstring né da `ARCH-INSTALL.md`), i blocchi ext4 che devono essere zero (bitmap/inode inutilizzati, journal) conservano il contenuto precedente: filesystem corrotto o file cancellati che "risorgono". `CHUNK_FILL` è definito a riga 30 ma `emit()` (56-65) non lo emette mai. Fix: emettere le run zero come FILL con valore 0 (`total_sz=12+4`, payload u32=0), oppure documentare/imporre `fastboot erase userdata` prima del flash del `.simg`.

## MEDIA

- `tools/config-audit.py:113,118` — **MUST_NOT contraddice la configurazione corrente:** `DRM_MSM` e `ARM_PSCI_CPUIDLE` sono elencati come vietati, ma `docs/FIELD-REPORT.md:129-130` dice che `build.sh` ora li *richiede*. L'audit esce 1 su una build corretta: o viene ignorato (perdendo i veri allarmi) o spinge a togliere simboli necessari. Fix: allineare le liste a `build.sh` o renderle dipendenti da un profilo (`--profile`).
- `tools/config-audit.py:202-204` — **Frammento esplicito mancante = successo silenzioso:** con `--fragment <path inesistente>` stampa `??` e prosegue senza incrementare `bad`; la sezione [2] su 0 simboli "passa" e il tool può uscire 0. Fix: contare l'errore (o uscire 2) per i path passati esplicitamente.
- `tools/parse-pstore.py:25 vs 122-129` — **Uso documentato impossibile:** il docstring promette `--dump-offset 0x200000`, ma argparse non lo definisce; chi lo passa secondo l'help ottiene errore e nessun parsing (rilevante proprio per i dump EDL con offset). Fix: aggiungere l'opzione (salta N byte prima della scansione) o toglierla dal docstring.
- `tools/decode-panic-qr.py:107-115` — **Accettazione raw-deflate senza controllo di fine stream:** basta >32 byte di output (nessun `eof`, nessun controllo `unused_data`), quindi un candidato sbagliato o un QR troncato produce "log completo" fatto di garbage/parziale e blocca la ricerca del candidato giusto. Fix: richiedere `d.eof` per il raw, provare tutti i candidati zlib prima del raw, validare che il testo assomigli a un log.
- `tools/scan-color-blocks.py:31-37,52-56` — **Falsi "clean":** ogni errore di decompressione restituisce `b""` e tag `clean`. Un kernel gzip con DTB appesa (`Image.gz-dtb`, che `gzip.decompress` rifiuta) o compresso lz4/zstd (restituito grezzo a riga 33) viene dichiarato pulito senza essere stato letto — esattamente il caso d'uso dello strumento (gate pre-flash). Fix: `decompressobj` con gestione di `unused_data` come in `img-audit.py`; su errore/compressione ignota stampare "non verificabile" ed uscire ≠0.
- `tools/beacon/umi-beacon.c:191-202` — **Il paint distrugge il marker se il framebuffer ≤16 MiB:** `umi_marker_write()` scrive prima, poi `todo = min(size, 16MiB)` dipinge senza escludere gli ultimi 4 KiB del marker; con size ≤16 MiB il colore sovrascrive il marker appena scritto e il boot successivo riporta "no previous marker", perdendo la diagnostica proprio quando serve. Fix: `todo = min(size - UMI_MARKER_OFFSET, 16MiB)` quando il marker è valido, o riscrivere il marker dopo il paint.
- `tools/ascii-logs.py:94-99` — `--apply` stampa i non-ASCII rimasti ma ritorna sempre 0: un eventuale uso in script/CI non può rilevare la conversione incompleta. Fix: `return 1 if lits2 else 0`.
- `tools/panel-seq-diff.py:35-42` — `zip(a,b)` tronca silenziosamente i pacchetti extra dell'array più lungo e lo script esce sempre 0: lunghezze diverse senza differenze nel prefisso comune non producono alcun `DIFF`. Fix: confrontare prima le lunghezze e uscire 1 se i due array differiscono.
- `tools/raw2sparse.py:50,111` — **Destinazione troncata prima della conversione:** `open(dst,"wb")` (con header placeholder a zero) distrugge un eventuale `.simg` precedente; un'interruzione a metà lascia un file parziale indistinguibile da uno valido finché non viene flashato. Inoltre input vuoto → `ZeroDivisionError` a riga 111. Fix: scrivere su file temporaneo + `os.replace` a fine conversione; gestire `size==0`.

## BASSA

- `tools/img-audit.py:72` — Messaggio falso: "offset 0 有 ARM\x64" per l'Image grezza; il magic è a offset 56 (il commento alle righe 42-45 lo chiarisce correttamente). Fix: scrivere "offset 56".
- `tools/img-audit.py:125` — Il controllo allineamento usa maschera 1 MiB (`0xFFFFF`) mentre il messaggio parla di allineamento 2 MiB: una base a 1 MiB (non 2 MiB) passa in silenzio. Fix: maschera `0x1FFFFF`.
- `tools/img-audit.py:36-46,75-76` — Il tool dichiara che ABL accetta anche `'UNCOMPRESSED_IMG'+20` byte, ma `unpack_payload` non lo riconosce mai e lo classifica "unknown" fatale: falso negativo su un'immagine che il tool stesso dice avviabile. Fix: rilevare il prefisso e trattarlo come raw a partire da offset 20.
- `tools/parse-pstore.py:107,142` — La validazione zona confronta `size` con l'intero dump invece che con i byte rimanenti dal suo offset: una zona vicina alla EOF viene accettata e lo slice tronca in silenzio (la rotazione a riga 146 lavora poi su buffer accorciato). Fix: `size <= len(data) - data_off`.
- `tools/extract-boot-fw.py:42-63,87` — Nessun controllo lunghezza prima di `unpack_from(blob,44)` e `org = blob[280:284]` (indicizzato a riga 62): un candidato-firma vicino alla EOF fa `IndexError`/`struct.error` invece di essere saltato. Fix: richiedere `len(blob) >= 284` (≥60 prima dell'unpack) e `continue` sugli altri candidati.
- `tools/panel-seq-diff.py:3,31-32` — Path hardcoded relativo alla CWD e `blocks[0]`/`blocks[1]` senza controllo: da qualunque altra directory o con un numero di array ≠2 crasha. Fix: path da argv o relativo allo script, guardia sul conteggio con messaggio chiaro.
- `tools/scan-color-blocks.py:40-60` — Esce sempre 0 anche quando trova i marker: inutilizzabile come gate automatico. Fix: ritornare 1 se qualche immagine è sporca o non verificabile.
- `tools/check-img.py:5,19-20` — Assume un singolo stream gzip puro: Image grezza o gzip+DTB → traceback; e non emette mai un verdetto/exit-code (le probe mancanti si devono notare a occhio). Fix: `decompressobj` con `unused_data`, errore pulito su file illeggibile.
- `tools/find-nonascii.py:11` — `sys.argv[1]` senza controllo: senza argomenti traceback invece di un usage con exit 2. Fix: controllo argc. (Per il resto strumento pulito.)

## Aree pulite

- `umi-beacon.c`: `of_node_put` corretto su entrambi i rami (150-152, 160), guardie su `!umi_marker`/`!umi_fb`, clamp di `stage` (131-132), nessuna race probe/remove (è initcall-only, niente binding driver). Stringhe tutte ASCII come promesso.
- `config-audit.py`: regex e sezioni [3]/[5] corrette; la rilevazione delle scritture malformate (incl. spazi finali) in colonna 0 funziona.
- `decode-panic-qr.py`: raggruppamento MSB-first, gruppi pieni da 4 cifre e validazione `>8191` corretti; il percorso zlib standard è sano (difetto solo sulla coda).
- `img-audit.py`: offset dell'header arm64 (magic a 56, campi riservati) e interpretazione `image_size > file` corretti.
- `parse-pstore.py`: scelta dell'offset header 64-bit (off=8) corretta e protetta dal bound su `size`; fallback strings funzionante.
- `raw2sparse.py`: packing header/chunk (28/12 byte) e backfill dei conteggi corretti, a parte la semantica DONT_CARE sopra.

## Da verificare

- `tools/beacon/umi-beacon.c:56-60` — I colori sono u32 scritti grezzi senza leggere il `format` del simple-framebuffer: con formato a ordine B/R invertito `0x000000ff` esce rosso, non blu. Verificare il `format` nel DT effettivo.
- `tools/beacon/umi-beacon.c:171` — Doppia `ioremap` dello stesso framebuffer (beacon + simpledrm) mai rilasciata: verificare attributi/coerenza cache con la mapping di simpledrm sul target.
- `tools/parse-pstore.py:92-110` — I dump ramoops reali hanno `ecc: 16` (`docs/TESTLOG.md:267`): il parser ignora gli ECC intercalati nel buffer persistente; verificare su un dump vero se il testo si garbla o si tronca a ogni settore.
- `tools/panel-seq-diff.py:21-24` — Si assume header pacchetto da 7 byte e wordcount big-endian (`k+5`,`k+6`): il DTS downstream è fuori scope, quindi non verificabile qui — controllare contro un pacchetto noto (se header 6 byte o wordcount LE, il parse diverge in silenzio).
- `tools/extract-boot-fw.py:26-31` — Si assume boot header v0/v1/v2 (kernel_size@8, page@36, kernel a offset=page): verificare la versione dell'immagine HyperOS di origine; con v3/v4 gli offset cambiano.
- `tools/ascii-logs.py:66-77` e `tools/find-nonascii.py:14` — La regex stringa relativa può agganciarsi a `'"'` letterali-carattere o a virgolette nei commenti e, con `--apply`, riscrivere span sbagliati; verificare i sorgenti bersaglio prima dell'uso. Inoltre la MAP promette "longest match first" (riga 15) ma applica l'ordine di lista: oggi nessuna coppia si sovrappone (verificato a vista), rischio solo per aggiunte future.
