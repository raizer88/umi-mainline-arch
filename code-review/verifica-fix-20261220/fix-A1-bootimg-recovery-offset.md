# Fix A1 — offset di `recovery_dtbo` in `BootImg.pack`

## Modifica fatta

In [tools/bootimg.py](<C:/dev/relay-demo/umi-mainline-arch/tools/bootimg.py>) `BootImg.pack` ora assegna `recovery_dtbo_offset` per header v1/v2: se `recovery_dtbo` non è vuoto vale `page_size + align(kernel_size, page_size) + align(ramdisk_size, page_size) + align(second_size, page_size)`, altrimenti vale 0. Il campo viene impostato prima di costruire l'header, quindi l'offset scritto è quello della sezione fisica dopo `second`. Per v0 non viene eseguito alcun nuovo ramo.

Anche il self-check di `cmd_pack` confronta ora `recovery_dtbo_size` e `recovery_dtbo_offset` dell'immagine riletta con quelli di `b`, per header v1/v2.

## File:righe toccati

- `tools/bootimg.py:214-220` — calcolo/azzeramento di `self.recovery_dtbo_offset` in `BootImg.pack`.
- `tools/bootimg.py:387-391` — confronti nel self-check di `cmd_pack`.

## Controlli eseguiti

- `python -B -c "import ast,sys; ast.parse(open(sys.argv[1],encoding='utf-8').read(),filename=sys.argv[1])" tools/bootimg.py` — nessun errore.
- Nessuna build e nessuno script del progetto eseguito; il comportamento a runtime di v1/v2 e v0 non è stato provato eseguendo `bootimg.py`.

## Dubbi

- I nuovi controlli del self-check sono limitati a v1/v2 perché v0 non ha i campi `recovery_dtbo_*` nell'header; il caso v0 con `--recovery-dtbo` resta invariato (è il finding distinto sulla sezione non dichiarata nel body) e non è stato toccato.
- Il calcolo usa i size dichiarati (`kernel_size`, `ramdisk_size`, `second_size`), come richiesto e come fa `parse`; non è stata aggiunta una verifica separata che il payload abbia lunghezza pari al size dichiarato.
