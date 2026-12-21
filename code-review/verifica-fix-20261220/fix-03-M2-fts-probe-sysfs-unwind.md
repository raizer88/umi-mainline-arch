# Fix 03-M2 — `fts_probe`: attributi sysfs raggruppati e unwind completo

## Modifica fatta

In `patches/fts-umi.c` i cinque `device_create_file()`/`device_remove_file()`
del probe sono ora un unico `attribute_group` (`cmd`, `enable`, `frame`, `dbg`,
`raw`, stessi nomi/modi/callback). Il gruppo viene aggiunto per ultimo, dopo
`input_register_device()` e `devm_request_threaded_irq()`: dopo
`device_add_group()` il probe non ha altri punti di errore.

Se `device_add_group()` fallisce, `fts_probe_cleanup()` rimuove il gruppo,
libera l'IRQ con `devm_free_irq()` e deregistra l'input con
`input_unregister_device()`, poi il probe torna con `dev_err_probe()`. Anche il
fallimento di `devm_request_threaded_irq()` ora deregistra l'input prima del
return (l'IRQ non e' stata richiesta, quindi non c'e' nulla da liberare).

`fts_remove()` usa `device_remove_group()` come prima operazione, quindi sul
percorso felice e in rimozione l'ordine resta quello precedente. La creazione
resta sotto lo stesso kobject del device (`attribute_group.name == NULL`):
stessi file sysfs, stessi permessi e stesse callback.

## File:righe toccati

- `patches/fts-umi.c:76` — aggiunto `#include <linux/sysfs.h>` per
  `attribute_group`/`device_add_group`.
- `patches/fts-umi.c:1715-1726` — `fts_attrs[]` con i cinque attributi e
  `fts_attr_group`; l'ordine e' quello delle vecchie create.
- `patches/fts-umi.c:1730-1735` — `fts_probe_cleanup()`: rimozione gruppo,
  `devm_free_irq()`, `input_unregister_device()`.
- `patches/fts-umi.c:1824-1828` — su errore di
  `devm_request_threaded_irq()` viene fatto `input_unregister_device()`.
- `patches/fts-umi.c:1833-1837` — `device_add_group()` come ultimo passo del
  probe; in errore chiama il cleanup centralizzato.
- `patches/fts-umi.c:1850` — `fts_remove()` sostituisce le cinque
  `device_remove_file()` con un `device_remove_group()`.

## Controlli eseguiti

- `git diff --check -- patches/fts-umi.c` -> exit 0.
- Riletto il diff utile e verificato che i cinque `dev_attr_*.attr` siano nel
  gruppo, che non restino `device_create_file()`/`device_remove_file()` per
  questi attributi e che il cleanup preceda il return sul fallimento di
  `device_add_group()`.
- Controllata la semantica delle API nella sorgente Linux v6.12 (non nel
  repo): `device_add_groups()` passa da `sysfs_create_group()`, che su errore
  rimuove i file parzialmente creati; `devm_device_add_group()` non e' stato
  usato perche' `device_add_group()` + cleanup esplicito deregistra IRQ/input
  prima del return.
- `devm_request_threaded_irq()` registra l'IRQ con devres
  (`kernel/irq/devres.c`), e `devm_free_irq()` distrugge quel devres prima di
  `free_irq()`. `input_register_device()` su un input allocato con
  `devm_input_allocate_device()` aggiunge il devres di
  `input_unregister_device()`; la deregistrazione esplicita toglie quel
  devres, mentre il successivo rilascio devres dell'allocazione dell'input ne
  fa cadere il riferimento. Cosi' l'input non resta ne' registrato ne'
  orfano.
- Nessuna build, nessuno script del progetto e nessun test runtime eseguiti
  (come richiesto); il C non e' stato compilato, la verifica e' statica e
  limitata a lettura/diff.

## Dubbi

- La verifica delle API e' sulla sorgente v6.12 di riferimento, non su una
  compilazione dell'albero 6.12.94 usato dal progetto.
- `device_remove_group()` in `fts_probe_cleanup()` e' ridondante quando
  `device_add_group()` fallisce (la pulizia dei file parziali e' gia' fatta da
  `sysfs_create_group()`), ma e' voluta per tenere il cleanup centralizzato
  anche se in seguito venisse aggiunto un errore dopo il gruppo.
- Il problema del driver non compilato/non bindabile (finding 1) resta e non
  e' stato toccato.
