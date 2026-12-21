# Benchmark CPU — 21/12/2026, kernel #15 (`6.12.94-umi`)

## Stato osservato

- `/sys/devices/system/cpu/cpufreq` è vuota: nessun `policy*`, nessun
  `scaling_governor` / `scaling_cur_freq`.
- `out/config-effective`: `# CONFIG_ARM_QCOM_CPUFREQ_HW is not set`,
  `# CONFIG_QCOM_CPR is not set`; `CONFIG_CPUFREQ_DT=y` e
  `CONFIG_CPU_FREQ_DEFAULT_GOV_SCHEDUTIL=y` restano senza driver utile.
- `cpu_capacity`: CPU0-3 = 448 (Kryo-4XX-Silver), CPU4-7 = 1024
  (Cortex-A77). `lscpu` non espone MAX/MIN MHz (`- -`).
- CPUidle PSCI è presente (WFI + `cpu-sleep`); non è DVFS.

## Metodo

- `openssl 4.1.0`, `openssl speed -evp sha256 -multi 8 -seconds 10`.
- Poi un test per cluster, 5 s ciascuno: `taskset -c 0|4|7 openssl speed -evp sha256 -seconds 5`,
  valore a 16384 byte.
- Temperature lette da `/sys/class/thermal/thermal_zone*` prima e dopo.

## Risultati

| Test | Attuale 21/12 | Riferimento CPU-FREQ 15/11 (fixed clock) | Riferimento cpufreq/CPR |
|---|---:|---:|---:|
| CPU0 (Silver) | 649.9 MB/s | ~643 MB/s | ~765 MB/s |
| CPU4 (Gold) | 448.1 MB/s | ~446 MB/s | ~1519 MB/s |
| CPU7 (Prime) | 531.9 MB/s | ~525 MB/s | ~1784 MB/s |
| multi 8, 16 KiB | **4.226 GB/s** | 4.44 GB/s | **9.39 GB/s** |

I sei valori per-child del test multi 8 (`Got: +F:...`): 642.8, 450.6, 647.7,
433.2, 494.9, 532.2, 531.7, 492.5 MB/s; somma 4.226 GB/s. Coincide con la riga
di riepilogo OpenSSL (`4225659.70k`).

Temperature: 35-39 C durante l'intera sessione di benchmark; dopo i test
pinned i sensori CPU/cluster erano 35.9-38.2 C. Nessun segnale di throttle
termico.

## Conclusione

Il kernel corrente si comporta come il vecchio fixed-clock: **niente scaling**
(non c'è un driver cpufreq registrato) e prestazioni aggregate a circa il
**45%** del riferimento cpufreq/CPR (9.39 GB/s), con i due cluster A77 a circa
un terzo della velocità di riferimento. Non è una regressione dei 36 fix del
20/12: il default `config/umi.config` ha `QCOM_CPR`/`ARM_QCOM_CPUFREQ_HW` in
`is not set` (e `umi-cpufreq.config` è il frammento opt-in); la build #15 non
ha passato `EXTRA_CONFIG`. Il report del 9/12 dice che la contraddizione
`=y`/`is not set` era stata risolta attivandoli, ma fu poi ripristinato il
default off per il gate di build.

Per riavere lo scaling va costruita un'immagine opt-in:
`EXTRA_CONFIG=config/umi-cpufreq.config ALLOW_CPUFREQ=1 scripts/build.sh`,
poi `pack-umi.py` con il DTB Wi-Fi corretto.

## Round 2 — kernel #16 con cpufreq/CPR opt-in (21/12, 20:25)

Build eseguita con `EXTRA_CONFIG=config/umi-cpufreq.config ALLOW_CPUFREQ=1`,
gate superato. `out/config-effective`:
`CONFIG_QCOM_CPR=y`, `CONFIG_ARM_QCOM_CPUFREQ_HW=y`,
`CONFIG_CPU_FREQ_DEFAULT_GOV_SCHEDUTIL=y`.
Immagine `out/boot-umi-cpufreq.img` (16.338.944 byte, SHA-256
`2B934C08F5947A35CDCE95292324323B49A329695A9A903B64F81E7F91204128`),
bootata con `fastboot boot`; kernel `6.12.94-umi #16 SMP PREEMPT Mon Dec 21
19:28:56 UTC 2026`.

Al boot: tre policy, driver `qcom-cpufreq-hw`, governor `schedutil`:

| policy | CPU | min MHz | max MHz | freq iniziali |
|---|---|---:|---:|---|
| policy0 | 0-3 | 300000 | 1804800 | 1804800 |
| policy4 | 4-6 | 710400 | 2419200 | 1574400 |
| policy7 | 7 | 844800 | 2841600 | 844800 |

Campioni ogni 0,5 s durante `openssl speed -evp sha256 -multi 8 -seconds 10`:
dopo il primo campione (614400 / 1574400 / 1516800) tutte e tre le policy
restano a **1804800 / 2419200 / 2841600** per tutti i 116 campioni; a carico
finito scendono (dopo 2 s: 1171200 / 940800 / 1190400; il desktop lascia un
carico di fondo ~1.5 e le frequenze oscillano, ma non restano inchiodate al
massimo). Peak termico 46,3 °C, nessun throttling: i massimi sono rimasti anche
nei blocchi successivi.

Benchmark:

| Test | Fixed clock (#15) | cpufreq #16 | Riferimento CPU-FREQ |
|---|---:|---:|---:|
| CPU0 Silver, pinned | 649.9 MB/s | **773.9 MB/s** | ~765 |
| CPU4 Gold, pinned | 448.1 MB/s | **1523.9 MB/s** | ~1519 |
| CPU7 Prime, pinned | 531.9 MB/s | **1794.2 MB/s** | ~1784 |
| `-multi 8`, 16 KiB | 4.226 GB/s | **8.372 GB/s** | 9.39 GB/s |

Guadagno: +19% Silver, +240% Gold, +237% Prime, **+98% aggregato**
(8.37 / 4.23 = 1.98x). I test pinned mostrano il cluster caricato che sale al
proprio massimo; i massimi per policy sono 1.8048 / 2.4192 / 2.8416 GHz.
