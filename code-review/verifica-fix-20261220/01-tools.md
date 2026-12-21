# Verifica fix 2026-12-20 — tools

Verifica statica del diff `HEAD` sui 10 file del perimetro. Ho letto anche i due finding originali e le doc citate; `ast.parse` passa su tutti i 10 file. Nessuno script è stato eseguito e non sono state fatte build o scritture fuori da questo report.

## Esito per file

| File | Fix nel diff | Giudizio |
|---|---|---|
| [tools/bootimg.py](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py>) | Valida `page_size`/`header_size`; salva `recovery_dtbo`; corregge lo SHA1 per v0/v1/v2; copia `trailing`; usa `decompressobj` per unpack; blocca `--header-version <2` con `--dtb`. | **DA CORREGGERE** |
| [tools/dtb.py](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb.py>) | Evita l'`IndexError` su `qcom,msm-id` con un solo elemento. | **DA CORREGGERE** |
| [tools/dtb-analyze.py](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb-analyze.py>) | Con `--ours`, fallisce esplicitamente se `parse` non è importabile o il file non si legge/parsa. | **DA CORREGGERE** |
| [tools/dts-check.py](<C:/dev/relay-demo/umi-mainline-arch/tools/dts-check.py>) | Loop ricorsivo sugli include; regex label senza àncora; push per i blocchi di override `&label {`. | **DA CORREGGERE** |
| [tools/ftb-parse.py](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-parse.py>) | Valida signature/versione; preferisce tabella a offset 44/header 68. | **DA CORREGGERE** |
| [tools/ftb-scan.py](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-scan.py>) | Magic su signature+versione soli; nome file include l'offset. | **OK** |
| [tools/gen-panel-dts.py](<C:/dev/relay-demo/umi-mainline-arch/tools/gen-panel-dts.py>) | Salta commenti in `find_block`; UTF-8 coerente; warning su token/proprietà sconosciute; un solo `panel-id`; `data-lanes` derivato da `lane_map_0123` o rifiuto. | **DA CORREGGERE** |
| [tools/pack-umi.py](<C:/dev/relay-demo/umi-mainline-arch/tools/pack-umi.py>) | `decompressobj` per kernel gzip+DTB; default `os_version`; cmdline/extra dal template; unlink dell'output se il self-check fallisce. | **DA CORREGGERE** |
| [tools/tile-ranges.py](<C:/dev/relay-demo/umi-mainline-arch/tools/tile-ranges.py>) | Sorgente pinctrl da argv/env/default; warning su coppie dispari; rimossi i pin chiave morti. | **MIGLIORE POSSIBILE** |
| [tools/unpack-bootimg.py](<C:/dev/relay-demo/umi-mainline-arch/tools/unpack-bootimg.py>) | Argomenti input/destinazione; check magic; verifica lunghezza kernel/ramdisk contro i size dichiarati. | **DA CORREGGERE** |

## Finding residui

### ALTA — `recovery_dtbo_offset` resta 0 — [tools/bootimg.py:246](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L246>)

- **Scenario**: `bootimg.py pack --header-version 1 --recovery-dtbo rd.bin --kernel Image.gz --ramdisk initrd ... -o out.img` (vale anche per v2). `cmd_pack` legge il payload alle righe 328–329, ma non assegna mai `b.recovery_dtbo_offset`; il campo resta il default 0 di `BootImg.__init__`. La sezione fisica viene invece scritta dopo `second`, allineata alla pagina.
- **Effetto**: l'header dichiara `recovery_dtbo_size=N` e `recovery_dtbo_offset=0`; il bootloader legge i byte dell'header, non il payload, quindi il DTBO di recovery non viene applicato e il self-check passa comunque. È un header v1/v2 formalmente invalido per un'immagine recovery.
- **Fix minimo**: prima di `pack()` calcolare e assegnare l'offset fisico `page_size + align(kernel_size, page) + align(ramdisk_size, page) + align(second_size, page)` (lo stesso usato da parse/dump) e verificarlo nel self-check.

### MEDIA — M2 ancora incompleta: il template perde `recovery_dtbo` — [tools/bootimg.py:328](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L328>)

- **Scenario**: `bootimg.py pack --template stock-v1.img --kernel ... --ramdisk ... -o out.img`, con `stock-v1.img` che contiene `recovery_dtbo`, senza `--recovery-dtbo`. Ora `BootImg.parse` popola `t.recovery_dtbo`, ma `cmd_pack` copia solo indirizzi, cmdline e `trailing`; alla riga 328 riparte sempre da `b""` quando `--recovery-dtbo` non è passato.
- **Effetto**: la sezione recovery scompare nel repack (size 0), senza errore; il payload letto dal template non viene mai usato. La parte M2 su parse/trailing è corretta, ma il caso template non è chiuso.
- **Fix minimo**: se `a.recovery_dtbo` è assente e il template è v1/v2, copiare `t.recovery_dtbo_size = len(t.recovery_dtbo)` e ricalcolare `recovery_dtbo_offset` nell'immagine nuova; se non lo si vuole ereditare, rifiutare esplicitamente invece di perderlo.

### MEDIA — header v0 ma corpo con sezione `recovery_dtbo` non dichiarata — [tools/bootimg.py:214](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L214>)

- **Scenario**: `bootimg.py pack --header-version 0 --recovery-dtbo rd.bin --kernel ... -o out.img`. Dopo la correzione M1 lo SHA1 v0 esclude correttamente recovery, ma `parts` lo include ancora sempre e lo concatena dopo `second`, con padding.
- **Effetto**: l'header v0 non ha i campi `recovery_dtbo_size/offset`, quindi quella zona diventa `trailing` per `parse`; l'immagine contiene un blocco non dichiarato (e il relativo padding) che un parser v0 non può attribuire. Il self-check confronta solo kernel/ramdisk/dtb e passa.
- **Fix minimo**: mettere `self.recovery_dtbo` in `parts` solo se `header_version >= 1`; per v0 rifiutare `--recovery-dtbo` (o ignorarlo esplicitamente, ma senza scrivere byte nel body).

### MEDIA — B2 aggirabile con `--template`; versioni >2 non rifiutate — [tools/bootimg.py:299](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L299>)

- **Scenario**: `bootimg.py pack --template stock-v2.img --header-version 0 --dtb d.dtb --kernel ...` produce ancora v2: `b.header_version = max(t.header_version, a.header_version or 0)` vale 2, quindi il nuovo controllo alle righe 343–348 non scatta. Inoltre `--header-version 3` viene accettato e scritto con layout v0–v2.
- **Effetto**: la versione esplicitamente richiesta dall'utente viene ignorata senza errore; una versione 3 produce un header di 1660 byte con semantica v3 diversa (campi vendor/ramdisk table non scritti), potenzialmente rifiutato dal bootloader. Il fix B2 copre solo il percorso senza template.
- **Fix minimo**: rifiutare `header_version` fuori da `{0,1,2}`; se `--header-version` è esplicito e il template/`--dtb` porterebbero a una versione diversa, dare errore invece di usare `max` in silenzio.

### MEDIA — `parse` non controlla che le sezioni stiano nel file — [tools/bootimg.py:106](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L106>)

- **Scenario**: boot image lunga almeno `page_size`, con `kernel_size` dichiarato più grande dei byte rimanenti (es. file 5000 B, pagina 4096, `kernel_size=1000`: `b.kernel` ne contiene 904). Basta anche un `dtb_size` oltre EOF.
- **Effetto**: `parse` accetta slice corte; `info` stampa i size dichiarati come se fossero presenti, `unpack` scrive un kernel corto senza errore. `align(kernel_size,p)` porta poi gli offset oltre EOF, trattando il resto come `trailing` vuoto. Un'immagine troncata sembra valida.
- **Fix minimo**: dopo ogni slice verificare `len(sezione) == size dichiarato` e che fine allineata non superi `len(data)` (per v1/v2 anche recovery e dtb); in caso negativo ` ValueError` esplicito.

### MEDIA — A1 non verifica `d.eof`: gzip troncato può uscire 0 senza estrarre il DTB — [tools/bootimg.py:285](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L285>)

- **Scenario**: `Image.gz-dtb` con lo stream gzip tagliato alla coda (CRC/ISIZE mancanti) o corrotto dopo l'output utile. `decompressobj` restituisce l'output senza sollevare se lo stream non arriva a Z_STREAM_END; `d.eof` non viene mai letto, e `embedded_dtbs()` converte quel caso in `hits=[]`. Un DTB appeso con stream troncato non viene quindi trovato né scritto.
- **Effetto**: `bootimg.py unpack` esce 0, scrive i segmenti e non scrive `kernel-appended.dtb`; `info` può dire "nessun DTB incorporato" invece di segnalare il gzip troncato. Il vecchio `gzip.decompress` su quel percorso falliva rumorosamente.
- **Fix minimo**: controllare `d.eof` dopo `decompress` (e gestire `unused_data` solo a stream concluso), sollevando un errore con la stessa cautela già usata da `embedded_dtbs()`; fattorizzare la decompressione per evitare la seconda chiamata alle righe 284–286.

### MEDIA — `qcom,msm-id` accetta qualsiasi revision — [tools/dtb.py:142](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb.py#L142>)

- **Scenario**: DTB con `qcom,msm-id = <356 0x0>;` e `qcom,board-id = <43 0>;`. Il controllo verifica solo `mid[0] == 356` e `len(mid) >= 2`, poi stampa `OK msm-id = <356 0x0>` ed esce 0.
- **Effetto**: il fix M5 elimina il crash, ma il "gate" di `pack-umi.py` approva un DTB con revision diversa da `0x20001` (kona v2.1), mentre messaggio e doc indicano proprio quel valore; ABL può non fare match e tornare a fastboot. Il fix è incompleto come validatore.
- **Fix minimo**: richiedere anche `mid[1] == 0x20001` nel ramo `else` (o usare la tupla attesa in un unico confronto) e fallire con messaggio specifico per la revision.

### MEDIA — M5 correlato non risolto: `dtb.parse` legge senza bounds — [tools/dtb.py:53](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb.py#L53>)

- **Scenario**: DTB troncato dopo l'header (o con `off_struct`/`totalsize` incoerenti): l'`unpack_from` della riga 53 o quello della riga 62 solleva `struct.error` non gestito; con `nameoff` oltre il blocco stringhe, `strings = data[off_strings:]` e `strings.index` leggono dentro strutture dati diverse. Nessun confronto tra `totalsize`, `len(data)`, `size_struct` e `size_strings`.
- **Effetto**: `dtb.py ids/props/ls/find/check` escono con traceback invece di un errore pulito; un DTB corrotto può essere parsato in modo parziale e produrre output fuorviante. Il finding originale lo segnalava esplicitamente come correlato a M5 e non è stato toccato.
- **Fix minimo**: validare header di 40 byte, `totalsize >= 40` e `<= len(data)`, offset/strutture/stringhe nei limiti; limitare il loop a `off_struct + size_struct` e la ricerca del nome a `off_strings + size_strings`.

### MEDIA — `--ours` senza `__symbols__` viene ancora ignorato in silenzio — [tools/dtb-analyze.py:134](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb-analyze.py#L134>)

- **Scenario**: `dtb-analyze.py dtbo.img --ours dtb-senza-simboli.dtb`, dove il DTB è valido ma compilato senza `-@` (oppure `parse` restituisce `root=None` per un blob che finisce subito con FDT_END). Se `root` manca, la riga 134 solleva `AttributeError` fuori dal `try`; se `sym` manca, `ours` resta vuoto.
- **Effetto**: nessun messaggio che il confronto sia impossibile; le annotazioni "主线已有真实节点/需占位" e l'elenco `dup` non compaiono, l'uscita è 0. Il fix copre solo import/lettura/parse falliti, non il caso in cui il file è leggibile ma privo della tabella necessaria alla comparazione.
- **Fix minimo**: se `--ours` è dato, richiedere `root` non nullo e il nodo `__symbols__` non vuoto; altrimenti `sys.exit` non nullo con messaggio esplicito; includere l'accesso a `root/sym` nel blocco di errore gestito.

### MEDIA — M9: override su una riga non fa il pop e rovina gli scope successivi — [tools/dts-check.py:92](<C:/dev/relay-demo/umi-mainline-arch/tools/dts-check.py#L92>)

- **Scenario**: DTS valido con override su una riga, per esempio `&foo { status = "okay"; };`, seguito da due nodi `bar { ... };` sullo stesso genitore. La nuova condizione vede `&` e `{`, fa `stack.append(set())` e `continue` senza guardare la `}` presente nella stessa riga.
- **Effetto**: lo scope dell'override resta sullo stack per sempre. I nodi successivi vengono confrontati contro quell'insieme invece che contro il vero genitore: duplicati reali non vengono più segnalati (falso negativo); viceversa lo stack può restare disallineato per il resto del file. Prima del diff la riga singola veniva ignorata e non corrompeva gli scope successivi: è una regressione introdotta dal fix. Lo stesso problema di fondo vale per i nodi aperti e chiusi sulla stessa riga (es. `ldo0 { regulator-name = ...; };` nel DTS attuale): il `}` non viene mai applicato.
- **Fix minimo**: non fare il push solo in base a una riga: calcolare il saldo delle graffe della riga (fuori da stringhe/commenti) e aprire/chiudere gli scope per ogni `{`/`}`; almeno non fare push dell'override se la riga contiene anche la sua `}` di chiusura e gestire i nodi inline.

### MEDIA — token non `0x` ancora scartati ma l'output corrotto viene scritto — [tools/gen-panel-dts.py:158](<C:/dev/relay-demo/umi-mainline-arch/tools/gen-panel-dts.py#L158>)

- **Scenario**: `on-command` misto, per esempio `<0x39010000 160 0x6f0 ...>` (cella decimale in mezzo a celle esadecimali). Il nuovo codice stampa un warning, esegue `continue` e restituisce comunque i token rimanenti; `toks` non è vuoto, quindi alle righe 222–230 viene emessa una `xiaomi,on-seq` più corta e disallineata, e il controllo "manca on-seq" a riga 234 passa.
- **Effetto**: il generatore esce 0 e scrive un `.dtsi` apparentemente valido con un flusso DSI corrotto (byte shift/mancanti), che il driver invierà al pannello. Un warning su stderr non impedisce l'artefatto pericoloso; M7(a) chiedeva di non perdere token in silenzio, ma la soluzione sicura deve rifiutare la conversione.
- **Fix minimo**: fare in modo che `to_bytes_hex` segnali l'errore (eccezione o valore sentinella) al primo token non valido e terminare `main()` prima di aprire l'output; non emettere mai una sequenza parziale. Stessa regola per overflow di `to_bytes(4,...)` se può capitare.

### MEDIA — M4: `decompressobj` accetta gzip troncato e ignora il DTB già accodato — [tools/pack-umi.py:83](<C:/dev/relay-demo/umi-mainline-arch/tools/pack-umi.py#L83>)

- **Scenario**: (a) si prendono i primi `len(Image.gz)-8` byte di un kernel valido (manca il trailer CRC/ISIZE): `decompressobj` può restituire la Image, `d.eof` resta `False`, ma nessuno lo controlla e il magic `ARM\x64` a offset 56 passa; il tool scrive l'immagine ed esce 0. (b) `--kernel out/Image.gz-dtb --dtb-mode v0-append --dtb d.dtb`: `d.unused_data` (il DTB del kernel) viene ignorato, poi la riga 194 accoda un secondo `dtb` al kernel che ne ha già uno.
- **Effetto**: (a) un kernel gzip troncato/corrotto supera il gate che il vecchio `gzip.decompress` respingeva e viene impacchettato come valido; il boot può fallire/andare in fastboot. (b) risultano due FDT consecutivi nel tail; quale venga scelto dipende da `DeviceTreeAppended` e il `--dtb` richiesto può essere ignorato. Il commento dice che il tail resta in `unused_data`, ma il codice non lo guarda affatto.
- **Fix minimo**: dopo `decompress+flush` richiedere `d.eof` e segnalare lo stream troncato; se `d.unused_data` non è vuoto validarlo come FDT (magic + `totalsize <= len`) o rifiutarlo. In modalità `v0-append`, rifiutare un kernel che ha già un FDT in coda oppure usarlo invece di accodarne un altro.

### BASSA — il template con `os_version=0` annulla il nuovo default — [tools/pack-umi.py:182](<C:/dev/relay-demo/umi-mainline-arch/tools/pack-umi.py#L182>)

- **Scenario**: `pack-umi.py --template vecchio-boot.img`, dove `vecchio-boot.img` è un'immagine valida con header `os_version=0` (es. prodotta dalla versione precedente o non stock). La riga 170 imposta 436208003, ma la riga 182 lo sovrascrive incondizionatamente con `t.os_version`.
- **Effetto**: il percorso con template può scrivere ancora `os_version=0`, cioè lo stesso caso che M3 doveva chiudere sul default; il gate non avverte. Con il template stock originale (436208003) non si vede.
- **Fix minimo**: `b.os_version = t.os_version or 436208003` (oppure errore esplicito se il template ha 0), lasciando comunque a `--os-version-int` l'eventuale override esplicito.

### MEDIA — `unpack-bootimg.py` non valida `page_size` né che l'header stia nel file — [tools/unpack-bootimg.py:18](<C:/dev/relay-demo/umi-mainline-arch/tools/unpack-bootimg.py#L18>)

- **Scenario**: file di 40 byte con magic `ANDROID!`, `page=4096`, `kernel_size=0`, `ramdisk_size=0`. Il controllo a riga 14 passa; le slice sono vuote; `len(kernel)==0` e `len(ramdisk)==0` passano; vengono scritti `kernel.bin` e `ramdisk.bin` vuoti ed esce 0. Con `page=3` (non potenza di due) e size artigianali si estraggono byte a partire da dentro l'header come kernel.
- **Effetto**: un'immagine non valida o troncata viene presentata come estratta con successo; i file prodotti sono vuoti o disallineati. Il fix M10 sulle lunghezze dichiarate non copre l'header stesso.
- **Fix minimo**: validare `page >= 2048` e potenza di due (non usare `or 2048` per nascondere un valore esplicito), richiedere `len(d) >= page`, e verificare che header/offset/sezioni (incluse quelle v1/v2) stiano nei limiti prima di scrivere.

### BASSA — `ftb-parse.py` può ancora andare in traceback su un FTB troncato — [tools/ftb-parse.py:39](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-parse.py#L39>)

- **Scenario**: file di 8 byte `55aa55aa01000000` (signature e versione valide, dati troncati). La nuova validazione passa; subito dopo `data[8]` solleva `IndexError`. Con meno di 28 byte anche le successive `u32` restituiscono valori parziali/silenziosi invece di un errore di file troncato.
- **Effetto**: invece di un messaggio pulito e exit non nullo, l'utile diagnostico esce con traceback; l'header noto a 68 byte non viene verificato prima di leggere i campi.
- **Fix minimo**: all'inizio rifiutare `len(data) < 68`, oppure prima di ogni `u32`/`data[8]` controllare i byte necessari; includere un messaggio "file troncato".

### BASSA — pinctrl valido ma senza `PINGROUP` produce tre zeri e successo — [tools/tile-ranges.py:57](<C:/dev/relay-demo/umi-mainline-arch/tools/tile-ranges.py#L57>)

- **Scenario**: `UMI_KERNEL_PINCTRL` (o il secondo argomento) punta a un file esistente ma diverso/versione diversa, per esempio `/dev/null` o un sorgente in cui il macro non matcha `PINGROUP(..., NORTH|SOUTH|WEST)`. Il regex alla riga 36 lascia `tiles = {}`, ma il programma prosegue.
- **Effetto**: stampa `WEST total 0`, `SOUTH total 0`, `NORTH total 0` e "nessun pin chiave riservato", uscendo 0: sembra una risposta valida invece di un percorso/sorgente non riconosciuto. Il percorso ora è configurabile, ma un valore sbagliato non viene distinto dal caso legittimo.
- **Fix minimo**: dopo la scansione, se `not tiles` uscire con errore esplicito ("nessun PINGROUP trovato in ...") e non stampare il riepilogo; aggiornare anche la usage con il secondo argomento/variabile.

### BASSA — `unpack-bootimg.py` resta un estrattore parziale v2 senza avviso — [tools/unpack-bootimg.py:25](<C:/dev/relay-demo/umi-mainline-arch/tools/unpack-bootimg.py#L25>)

- **Scenario**: boot image v2 normale con `dtb_size > 0` e, se presenti, `second`/`recovery_dtbo`. Lo script legge solo kernel e ramdisk e non guarda `header_version` né i campi successivi all'offset 40.
- **Effetto**: esce 0 dopo aver scritto solo `kernel.bin`/`ramdisk.bin`; il DTB (e gli altri segmenti) non viene estratto né segnalato come non supportato. Il fix M10 ha aggiunto argv e controlli di troncamento, ma non ha chiuso la parte "ignora second/dtb/recovery (header v2)" del finding originale.
- **Fix minimo**: leggere `header_version`, estrarre anche le sezioni v1/v2 con i loro size/offset (riusando `BootImg` se possibile) oppure fallire/avvisare esplicitamente che l'estrazione è parziale.

## Da verificare

- **ABL e i simboli esterni**: il commento di [tools/pack-umi.py:168](<C:/dev/relay-demo/umi-mainline-arch/tools/pack-umi.py#L168>) cita `boot_verify`; il valore 436208003 e il limite `DT_SIZE_2MB` sono ricavati dalle note di ricerca ([docs/notes/RISK-AUDIT-2.md](<C:/dev/relay-demo/umi-mainline-arch/docs/notes/RISK-AUDIT-2.md>)), non da sorgenti ABL nel repo. Da verificare su ABL: se `os_version` deve essere esattamente quel valore, se 0 viene rifiutato, se il limite è `< 2 MiB` o `<= 2 MiB` (il codice rifiuta `len(dtb) >= DTB_MAX` alle righe 147–149), e se `DeviceTreeAppended` accetta/come sceglie due FDT consecutivi o uno stream gzip troncato.
- **AVB/trailing copiato dal template**: [tools/bootimg.py:309](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L309>) copia `t.trailing` e [tools/bootimg.py:253](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L253>) lo riscrive in coda a un'immagine con payload/header cambiati. Se `trailing` contiene una firma/footer AVB, quella firma non copre i nuovi byte: va verificato su un'immagine stock reale e sul comportamento di `fastboot` (stato orange/unlocked) se conservarla aiuti o se vada rimossa/rifatta. Il solo codice non decide.
- **Layout FTB di altri chip**: [tools/ftb-scan.py:5](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-scan.py#L5>) ora accetta qualsiasi chip e [tools/ftb-scan.py:24](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-scan.py#L24>) assume sempre header 68 e size a offset 44; [tools/ftb-parse.py:47](<C:/dev/relay-demo/umi-mainline-arch/tools/ftb-parse.py#L47>) preferisce lo stesso layout. La doc [docs/TOUCH.md](<C:/dev/relay-demo/umi-mainline-arch/docs/TOUCH.md>) conferma il file j2 (68 + 113996 + 3488), non gli altri controller/versioni: verificare nel driver FTS vendor se `parseBinFile()` usa gli stessi offset per tutti i chip.
- **Semantica di `lane_map_0123`**: [tools/gen-panel-dts.py:282](<C:/dev/relay-demo/umi-mainline-arch/tools/gen-panel-dts.py#L282>) rifiuta i valori diversi da `0123` (sicuro), ma per `0123` assume che tutte e quattro le lane siano attive e in quell'ordine; gli stati `lane-X-state` sono stati scartati. Serve il binding/sorgente downstream per confermare che `lane_map_0123` da solo implichi davvero 4 lane attive in tutte le varianti, e se rifiutare le altre mappature sia una limitazione accettabile.
- **Concatena cmdline a 512+1024**: [tools/bootimg.py:124](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py#L124>) ricostruisce con uno spazio tra `cmdline` e `extra_cmdline`; se kernel/ABL li concatenano senza spazio, un token a cavallo del confine si spezza. Il dubbio originale resta e va verificato su un'immagine reale o sul bootloader.
- **`rep` in `reserved-memory`**: [tools/dtb.py:203](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb.py#L203>) assume due celle address+size per intervallo; corretto per sm8250 ma non generico se il DTB usa `#address-cells/#size-cells` diversi. Resta il limite originale.
- **`nameoff` nel blocco stringhe DTBO**: [tools/dtb-analyze.py:60](<C:/dev/relay-demo/umi-mainline-arch/tools/dtb-analyze.py#L60>) cerca il nome con `blob.index` senza limitare a `off_strings + size_strings`; su un DTBO corrotto può leggere in altre strutture. Il nuovo controllo degli errori riguarda `--ours`, non `fdt_walk`.
