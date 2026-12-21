# 08 — Recensione: tools per boot image, DTB e pannelli

Scope: i 10 file della richiesta; docs BUILD.md, DISPLAY.md, DIAGNOSIS.md, TOUCH.md, notes/RISK-AUDIT-2.md. Sola lettura, nessuna build/flash/adb (due ipotesi verificate in memoria con python). Python: niente use-after-free/locking da kernel; i difetti sono di formato, percorsi ed errori non gestiti.

## ALTA

### A1 `bootimg.py:268-276` — `unpack` crasha sugli `Image.gz-dtb`, il formato che il tool dichiara supportato
Con DTB appeso dopo il gzip, `gzip.decompress(kernel)` solleva `BadGzipFile` (verificato: la coda FDT viene trattata come secondo membro). Esce con traceback e `kernel-appended.dtb` non viene scritto, contrariamente a `embedded_dtbs()` (righe 137-144) che usa apposta `decompressobj`. Fix: stessa ricetta di `embedded_dtbs()`, offset FDT calcolato su `unused_data`.

### A2 `pack-umi.py:207-242` — l'immagine che fallisce l'autocheck resta su disco, pronta da flashare
Il file viene scritto (riga 208) e verificato solo dopo: se il self-check fallisce si esce 4, ma `out/boot-umi-*.img` rimane accanto a quelle buone. Fix minimo: scrivere su temporaneo e rinominare solo se `ok`, o `os.unlink(out)` nel ramo di fallimento.

## MEDIA

### M1 `bootimg.py:216-219` — SHA1 `id` non conforme per header v0
`pack()` include sempre la parola `recovery_dtbo_size`; per v0 la specifica AOSP non la prevede (verificato: digest divergente). Le immagini v0-append di `pack-umi.py` nascono con `id` sbagliato rispetto a `mkbootimg`. Fix: includere size/offset recovery solo da v1, `dtb` solo da v2.

### M2 `bootimg.py:105-109,75,242` — parse perde `recovery_dtbo`; repack da template perde anche il footer
In parse la sezione recovery è saltata con `off += align(...)` senza salvarla (`b.recovery_dtbo` resta `b""`); `cmd_pack` non copia mai `t.trailing` dal template. Un boot.img ripacchettato da bozza stock perde sezione e coda AVB senza avviso. Fix: salvare il payload in parse e copiare `trailing` dal template in `cmd_pack`.

### M3 `pack-umi.py:161,170-176` vs `docs/BUILD.md:63` — il template NON fornisce la cmdline
BUILD.md promette "legge il template (indirizzi/page/cmdline)", ma il blocco template copia page/os_version/indirizzi e stampa la cmdline stock senza usarla: resta `DEFAULT_CMDLINE`/`--cmdline` (riga 161; CMDLINE_FORCE la rende decorativa, come avverte il tool a righe 238-239). `bootimg.py:293-294` la copia: i due packer si comportano diversamente. Fix: copiare cmdline/extra dal template o correggere BUILD.md.
Stesso file, `pack-umi.py:104-107,154-160,171`: senza `--template` né `--os-version-int` il percorso di default scrive `os_version=0`, mentre il commento a riga 171 afferma che `boot_verify` ABL lo controlla (stock 13.0.0 = 436208003). Fix: default a 436208003 o rifiuto senza template.

### M4 `pack-umi.py:78` — un `Image.gz-dtb` passato come `--kernel` viene rifiutato come gzip corrotto
`check_kernel_payload` usa `gzip.decompress`: stesso `BadGzipFile` di A1. Il tool sa produrre il formato appeso (`--dtb-mode v0-append`) ma non sa accettarlo in ingresso. Fix: `decompressobj` come in A1.

### M5 `dtb.py:141-147` — `ids` crasha con `IndexError` se `qcom,msm-id` ha un solo elemento
Il controllo a riga 125 gestisce `len(v)<2` per la stampa, ma il test a riga 146 accede a `mid[1]` quando `mid[0]==356` senza garanzia di lunghezza: traceback invece di exit 1. In `pack-umi.py` il subprocess fallito blocca comunque il pack (fail-safe), ma l'uso diretto è rotto. Fix: `len(mid)>=2` nel secondo ramo. Correlato, `dtb.py:52-93`: nessun controllo di bounds — DTB troncato/corrotto produce `struct.error`/ValueError grezzi invece di un errore pulito.

### M6 `dtb-analyze.py:28-31,122,148-150` — `--ours` ignorato in silenzio se `dtb.py` non è importabile
L'import è in try/except che azzera `parse`; con `--ours` presente ma `parse=None` (o file illeggibile dopo slicing) il confronto label-produzione/placeholder viene saltato e il tool esce 0 con marcature assenti: conclusione "nessun pericolo" non supportata. Fix: se `--ours` è dato e `parse` è None o il file non si apre, errore esplicito e uscita != 0.

### M7 `gen-panel-dts.py:141,196-197,180-183` — conversioni silenziose di dati pannello
(a) `to_bytes_hex` su `<...>` riconosce solo token `0x...`: celle decimali vengono scartate senza segnalazione; se miste a esadecimali, `on-seq` risulta corrotto ma non vuoto e supera il controllo di riga 212. (b) Proprietà downstream non in RENAME/DROP vengono scartate in silenzio (righe 196-197): il `.dtsi` sembra completo ma può mancare proprietà necessarie al driver. (c) Se la sorgente ha sia `mi,panel-id` sia `mi,panel-id1`, vengono emesse due righe `xiaomi,panel-id` (proprietà duplicata, dtc la rifiuta). Fix: warning esplicito per token non-0x e per proprietà sconosciute; emettere `panel-id` una sola volta.

### M8 `gen-panel-dts.py:257` — `data-lanes = <0 1 2 3>` hardcoded per ogni variante
Il generatore copia `lane-map` come stringa ma non la usa mai per derivare le lane: una variante a 2 lane verrebbe emessa con 4 lane DPHY e commento "lane-0..3-state" non verificato sui dati sorgente (gli stati lane sono tra le proprietà scartate da M7b). Fix: derivare le lane da lane-map/stati sorgente, o rifiutare valori non `lane_map_0123`.

### M9 `dts-check.py:93-102` — i blocchi `&label { ... }` corrompono il controllo duplicati
Le righe `&ref {` non fanno push (escluse esplicitamente), ma la loro `}` fa pop sullo stack del padre: dopo il primo override, i controlli "stesso padre" confrontano set sbagliati → falsi positivi/negativi proprio nei file in stile override usati da umi. Fix: push anche per gli override o ignora i `}` corrispondenti.

### M10 `unpack-bootimg.py:5-23` — script usa-e-getta travestito da tool
Path hardcoded `tmp/armbian/boot.img`, nessun argomento, ignora second/dtb/recovery (header v2), scrive file corti senza avviso se l'immagine è tronca (`d[page:page+ksize]` si accorcia in silenzio). Fix minimo: argv per input/destinazione e controllo lunghezza vs size dichiarate; o rimozione/depreca dichiarato in testa.

### M11 `ftb-scan.py:5,34` + `ftb-parse.py:34,47` — scanner FTB più stretto di quanto prometta
Il docstring dice "every .ftb blob", ma MAGIC include chip `36 39` e versione 1: blob di altri controller FTS non vengono trovati, in silenzio. Inoltre due blob con stesso fw/cfg si sovrascrivono (nome da fw+cfg, riga 34): conteggio `n` ≠ file salvati. `ftb-parse.py` accetta signature sbagliata (stampa "expect" ma prosegue) e sceglie la section table al primo match tra offset 28..96: un match coincidentale stampa dimensioni errate come fatti. Fix: magic su signature+versione soltanto e nome con offset; in parse, validare signature e preferire offset 44/header 68 noti.

### M12 `tile-ranges.py:29` — path sorgente kernel hardcoded `/root/linux/...`
Fuori dalla WSL dell'utente crasha con `FileNotFoundError` (traceback), pur essendo citato in DISPLAY.md come strumento di verifica standard. Fix: percorso da argv/variabile ambiente con default attuale.

## BASSA

### B1 `bootimg.py:42-43,82,100-102,241` — robustezza su header corrotti
`page_size=0` → divisione per zero in `align`; file < 4096 rifiutato anche con page 2048; `pack` con page < header (1660) scrive header che deborda sulla zona kernel senza controllo. Fix: validare `page` potenza di due ≥ 2048 e `len(head)<=page` prima di scrivere.

### B2 `bootimg.py:325-329` — `--dtb` impone header v2 senza dirlo
Con `--header-version 0 --dtb` esplicito, il codice alza silenziosamente a v2: l'utente crede di produrre un v0-append. Fix: warning o errore se la versione è stata fissata dall'utente.

### B3 `dts-check.py:145-150,30` — include annidati seguiti per un solo livello; label solo a inizio riga
Le `.dtsi` incluse da altre `.dtsi` raccolte dopo non vengono scandite di nuovo (snapshot `list(files)`), e `RE_LABEL_DEF` richiede la label a inizio riga: label inline → falsi "manca definizione". Fix: loop finché la lista cresce; regex senza àncora di riga.

### B4 `tile-ranges.py:43-48,56-60` — coppie dispari e pin morti silenziosi
Con numero dispari di valori in `gpio-reserved-ranges` l'ultimo viene perso senza avviso; `disp-rate`/`esd` sono in lista ma saltati al check successivo (`continue`), sezione "pin chiave" incompleta senza nota. Fix: errore/warning su conteggio dispari, rimuovere le voci morte.

### B5 `gen-panel-dts.py:108-127,171` — parser blocchi sensibile a commenti; lettura latin1/scrittura utf-8
`find_block` non rimuove i commenti: una `}` in un commento chiude il blocco in anticipo (irrilevante per output dtc, reale per `.dts` scritti a mano). Lettura latin1 + scrittura utf-8 (righe 262-267, ramo enc sempre utf-8) corromperebbe eventuali stringhe non-ASCII. Fix: strip commenti prima del bilanciamento; un'encoding sola.

## Aree pulite (nessun difetto trovato)

- `bootimg.py` layout v2 (header_size 1660, allineamenti, offset dtb in dump) e `embedded_dtbs()` con `decompressobj`+`unused_data`: corretti.
- `pack-umi.py` controlli pre-scrittura (gzip/ARM\x64 a offset 56, FDT, < 2 MiB, dtb_size>0 in v2, exit≠0): presenti e bloccanti (salvo A2/M4).
- `dtb.py ids`: solo nodo radice per gli id ABL, attesi umi (board 43, msm 356) coerenti con docs/DIAGNOSIS.md; il crash M5 è solo su proprietà malformata.
- `gen-panel-dts.py` espansione celle a 4 byte big-endian (righe 130-145): corretta e coerente con DISPLAY.md §4 (652 byte/59 pacchetti); blocco se manca `on-seq`.
- `ftb-parse.py` sui file reali j2: layout trovato coerente con i valori in TOUCH.md (113996+3488, header 68).

## Da verificare (non deducibile dal solo codice in scope)

- `bootimg.py:119,337-338`: cmdline > 512 byte viene spezzata tra campo e extra; `cmdline_str` ricuce con uno spazio. Se kernel/ABL concatenano senza spazio, un token a cavallo dei 512 byte risulta spezzato in due parametri. Serve test su immagine reale o doc ABL.
- `dtb.py:203-212`: `check` assume coppie address/size da 2 celle per `reg` in reserved-memory (vero per sm8250, non generico): DTB con celle diverse darebbe intervalli sbagliati senza avviso.
- `dtb-analyze.py:60`: il nome proprietà è cercato con `blob.index` non limitato al blocco stringhe: con `nameoff` corrotto può leggere fuori strings block invece di fallire pulito. Solo su dtbo corrotto.
