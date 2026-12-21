# 05b — Patch PCIe/UFS/GPIO (parte non coperta dalla 05)
Scope: 15 file in `patches/` + `docs/WIFI.md,UFS-LPM.md,KONA-COMPATIBLE.md,FIELD-REPORT.md,ARCH-INSTALL.md`. Solo lettura.
Severità: ALTA=rottura certa/silenziosa; MEDIA=effetto concreto probabile; BASSA=limitato/ingannevole. Non decidibili in "Da verificare".
Nota positiva: quasi tutti gli script fanno `assert`/`sys.exit` rumoroso su ancora mancante; gravi sono i fallimenti silenziosi e l'ordine di catena.

## apply-umi-patches.sh
- **ALTA `patches/apply-umi-patches.sh:23-27`+`pcie-qcom-ltssm-debug.py:36-40`**: early-poweron(v1/v2) inserisce il blocco tra `clear_aspm` e `qcom_ep_reset_deassert`, ma ltssm-debug ancora su quelle due righe adiacenti: dopo v1/v2 l'ancora non esiste, `assert` riga 40 fallisce, `set -eu` ferma la catena a metà (early ok, LTSSM/PERST/UFS/kona no), contro `docs/FIELD-REPORT.md:144-145`. Fix: eseguire ltssm-debug **prima** di early-poweron (blocchi coesistono prima/dopo deassert), o ancorarlo alla sola riga deassert.
- **ALTA `apply-umi-patches.sh:15-20,37,44-50`**: `TREE` usato per controlli/grep ma passato solo a `qcom-kona-compatible.py:37`; gli altri hardcodano `/root/linux` (`early-poweron.py:15,early-poweron2.py:11,ltssm-debug.py:7,ltssm-after.py:6,perst-delay.py:7,revert:9,umi-extra:17,ufs:17,fix-node:8`). Con `TREE=/altro` patcha `/root/linux` e verifica `/altro`; grep righe 45-49 sono `||true`+`head`, exit 0 anche se marker manca. Fix: `os.environ.get("TREE","/root/linux")` in ogni script (come `qcom-kona-compatible.py:28`); `grep -q` fallibili; grep riga 45 distingue v1/v2 (`early WLAN power-on` matcha entrambi).
- **MEDIA `apply-umi-patches.sh:23-42`**: non chiama mai `gpiolib-shared-reserved-guard.py`,`gpi-sm8250-ee-offset.py`, refclk (solo `revert`, no-op su albero fresco). GPIO/GPI orfani, nessun doc li cita: se nemmeno `build.sh` li chiama (v. Da verificare), build da zero (`ARCH-INSTALL.md:31`) perde guardia righe riservate (pinctrl -22, niente GPIO/touch/i2c) e EE-offset GPI (timeout DMA). Fix: aggiungerli con path espliciti o documentare dove applicati.

## PCIe early power-on
- **MEDIA `pcie-qcom-early-poweron.py:47-66`**: v1 usa consumer `qca6390-pmu` che `pwrseq_qcom_wcn_match()` rifiuta (`-EPROBE_DEFER`, cfr. `early-poweron2.py:2-7`,`WIFI.md`§10.2): sicura solo transitoria in catena; da sola o se v2 fallisce (`assert:21`) resta patch nota-errata. Usa `of_find_device_by_node:53` senza `<linux/of_platform.h>` (arriva solo in coda via `umi-extra.py:22-27`). Fix: unico script che inserisce direttamente blocco `wifi@0`+include.
- **MEDIA `fix-node-names.py:11-19`**: replace globale `"pcie@0"->"pcie"`,`"wifi@0"->"wifi"` senza assert conteggi: se eseguito prima di v2 o su nomi già corretti stampa `x0`, exit 0 (no-op silenzioso), poi v2 inserisce nomi mai matchanti (`of_get_child_by_name` usa `np->name` senza unit, righe 2-5) con log `no wifi@0 node`; riscrive anche commenti. Fix: fallire se conteggi 0, o nomi corretti in v2 (`:51-52`) ed eliminare script.
- **MEDIA `early-poweron.py:56-65`+`early-poweron2.py:63-74`**: errori ingoiati: `devm_pwrseq_get` IS_ERR, create `wifi@0` fallita, ritorno `pwrseq_power_on()` solo `dev_info`, poi rilascia PERST# a scheda spenta: stesso sintomo opaco LTSSM 0x0 da diagnosticare. Fix: `dev_err/warn`; se `power_on` fallisce non deassertare PERST.

## LTSSM
- **MEDIA `pcie-qcom-ltssm-debug.py:10-12`+`ltssm-after.py:9-11,31-35`**: marker troppo largo: debug = presenza `ELBI_SYS_STTS`, che after inserisce da sola (usa simbolo senza define). After-prima-di-debug → debug esce senza define né sonda, build `ELBI_SYS_STTS undeclared`; salva solo `umi-extra.py` in coda (docstring `:5-10` descrive il bug) ma sonda debug resta mancante in silenzio. Analogo debole: `perst-delay.py:10` (`T_PVPERL` ovunque). Fix: marker unico (frase commento inserito / `#define`, come `umi-extra.py:29,36`).
- **BASSA `ltssm-debug.py:35-64`**: sonda subito dopo deassert legge sempre `state=0x0` (training non partito; `WIFI.md`§9.2 ammette, valida solo after). In produzione: `readl`+log fuorviante a ogni boot. Fix: tenere solo `ltssm-after.py` in catena o marcare la prima diagnostica rimovibile.

## REFCLK
- **ALTA `pcie-qcom-refclk.py:16-18`**: falso positivo documentato in repo: `"PARF_PHY_REFCLK" in t` matcha già percorso ipq8064 upstream, su 6.12 intatto stampa "already patched" senza aggiungere nulla (`refclk-sm8250.py:14-16`). No-op silenzioso se eseguito a mano; fuori catena ma senza avviso obsolescenza. Fix: cancellare o marker `PHY REFCLK before`.
- **MEDIA `revert-pcie-refclk.py:12-26`**: rimuove solo blocco `sm8250 REFCLK wa`: lascia `#define` di `refclk-sm8250.py:30-42` e ignora variante `refclk.py` (marker diversi, blocco in host_init): se applicata, revert in catena (`apply:29`) esce 0 "not present" lasciando programmazione dichiarata dannosa (`:3-5`). Fine al primo `\t}\n:21` fragile a `if{}` interno. Fix: entrambi marker, via anche define, verifica assenza `PHY_REFCLK` in apply.
- **BASSA `refclk-sm8250.py:30-49`**: `replace(...,1)` su prima occorrenza senza contesto funzione (`#define PARF_DEVICE_TYPE`, `clk_bulk_prepare_enable+goto`): se init 2_1_0/ipq8064 condivide pattern, atterra nella funzione sbagliata, compila, nessun effetto sm8250. Nomi incoerenti tra varianti (`PARF_` vs `PCIE20_PARF_`, stesso 0x4C). Fix: ancorare con firma `init_2_7_0`.

## PERST
- **BASSA `pcie-qcom-perst-delay.py:29-38`**: `msleep(120)` resta in catena (`apply:28`) benché `WIFI.md`§9.4: "ancora 0x0", §7.5 temporizzazione upstream sufficiente: ritardo fisso senza beneficio; commento cita `T_PVPERL` come attesa *dopo* deassert mentre vincolo è assert prima del rilascio (già `msleep(100):26`). Fix: fuori produzione (esperimento) o correggere commento.

## UFS e kona
- **BASSA `ufs-disable-lpm.py:20-54`+`UFS-LPM.md:61-62`**: tra le più solide (blocco intero, exit rumoroso `:54`, snippet doc identico), ma marker=sola proprietà: commento/edit manuale che la cita → "already patched" senza toccare `ufs_qcom_set_caps`. Doc "clears caps" vs codice che non imposta flag se proprietà presente (`:42-49`): equiv. su `hba` azzerato. Fix: marker su commento inserito; wording "does not set".
- **BASSA `qcom-kona-compatible.py:58-72`**: `TREE` corretto (`:28`, unico PCIe-adjacente), ancore rumorose, ma `patch()` scrive 1° file prima di verificare 2°: ancora `qcom_pd_mapper:44-45` mancante → catena aborta a metà, re-run no-op su 1° (marker `qcom,kona:62` anche in commento). Fix: verificare entrambe ancore prima di scrivere; marker su righe codice.

## GPIO/GPI
- **MEDIA `gpiolib-shared-reserved-guard.py:35-37`**: idempotenza su `gpiochip_line_is_valid`, API comune non marker: se 7.x la referenzia già altrove (Da verificare), esce "already patched" senza guardia, registrazione chip continua a fallire -22 su riservate. Fix: marker su commento inserito (`:44-48`).
- **BASSA `gpiolib-shared:29`+`gpi-sm8250-ee-offset.py:31-35`**: usage gpiolib dice `<path to gpi.c>` (copia GPI, file sbagliato indotto); gpi marker=solo `-dma-0`: applicazione parziale senza `-1` mai completata. Fix: usage corretto; marker `-0` **e** `-1`. (Uscita 1+messaggio su ancora mancante: corretto.)

## Doc
- **BASSA incoerenze**: `KONA-COMPATIBLE.md:56-63` "honours TREE"/"runs together" vero solo per kona (v. ALTA TREE); `ARCH-INSTALL.md:31` "PCIe+UFS" omette kona, CS35L41 in catena (`apply:41-42`, fuori scope 05b), GPIO/GPI/refclk. Fix: unico elenco esatto di cosa applica la catena, esclusi dichiarati.

## Da verificare
- `scripts/build.sh` (fuori scope) applica gpiolib/gpi/refclk? Sì→MEDIA apply diventa doc; No→è ALTA.
- Unicità ancore prima-occ. in `pcie-qcom.c` 6.12.94: `qcom_ep_reset_deassert(pcie);` (`early-poweron.py:32`), `clk_bulk_prepare_enable` (`refclk-sm8250.py:45-48`):precedenti/resume = sito sbagliato.
- `gpiolib-shared.c` 7.x: `gpiochip_line_is_valid` già altrove? Variabile `gc` della guardia (`:49-51`) in scope con quel nome?
- Doppio `pwrseq_power_on()` runtime: early su `wifi@0` manuale + `pci-pwrctl-pwrseq` post-enumerazione: 2ª richiesta WLAN_EN già detenuta = `-EBUSY` (cfr. `WIFI.md`§10.1)?
- EE-offset `0x1000/0x6000` (`gpi-sm8250.py:41-42`) e compatible `-dma-0/-1` nel DTS in uso (DTS fuori scope).
- Include: `<linux/of.h>` per `of_property_read_bool` (`ufs:42`), `<linux/field.h>` per `FIELD_GET` (LTSSM `:62/:35`): doc dicono build ok su 6.12.94, header fuori scope.
