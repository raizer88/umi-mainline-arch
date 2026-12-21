# Installazione permanente del kernel #16 con cpufreq/CPR — 21/12/2026

## Backup

- Partizione: `/dev/disk/by-partlabel/boot` -> `/dev/sde50`, 134.217.728 byte
  (128 MiB), magic `ANDROID!`.
- SHA-256 del contenuto precedente: `9491f3153ed8e056b15fd5b713ee033bb23c3e9622ed4858773418a2ebc8019d`.
- Dump completo sul PC (verificato, stesso hash del telefono):
  `C:\Users\panza\Downloads\bingo\tmp\boot-before-cpufreq-20261221.img`.

## Immagine scritta

- `out/boot-umi-cpufreq.img` — 16.338.944 byte, SHA-256
  `2b934c08f5947a35cdce95292324323b49a329695a9a903b64f81e7f91204128`.
- Copiata in `/tmp/boot-umi-cpufreq.img` sul telefono, stesso hash.
- Scritta con `dd if=/tmp/boot-umi-cpufreq.img of=/dev/disk/by-partlabel/boot bs=1M conv=fsync`
  + `sync`. La partizione è rimasta da 134.217.728 byte.
- Riletti i primi 16.338.944 byte dal blocco: hash identico; `cmp -n 16338944` identico.

## Riavvio normale

- `systemctl reboot` (niente fastboot). SSH USB di nuovo raggiungibile dopo 46 s.
- `uname -a`: `6.12.94-umi #16 SMP PREEMPT Mon Dec 21 19:28:56 UTC 2026`.
- Tre policy `qcom-cpufreq-hw` presenti, tutte con `schedutil`.
- Dopo l'attesa del timer Wi-Fi (90 s): `wlan0` UP, `wpa_state=COMPLETED`,
  `key_mgmt=SAE`, `freq=5745`, IPv4 192.168.1.250/24, default via 192.168.1.1,
  ping 1.1.1.1 0% loss, `https://archlinux.org` 200.
- `timedatectl`: clock di sistema sincronizzato (NTP via Wi-Fi); RTC resta
  1970-01-27 (limite noto separato).

## Default del progetto

- `config/umi.config`: rimosse le due righe `# CONFIG_QCOM_CPR is not set` /
  `# CONFIG_ARM_QCOM_CPUFREQ_HW is not set`; restano i `=y` in testa.
- `scripts/build.sh`: il gate ora fa `check_y` su entrambi i simboli (non più
  `check_n` se manca `ALLOW_CPUFREQ`); `ALLOW_CPUFREQ` resta un no-op.
- Build di default eseguito senza `EXTRA_CONFIG`/`ALLOW_CPUFREQ`: exit 0,
  `out/config-effective` contiene entrambi `=y`.
- Aggiornati `docs/CPU-FREQ.md`, `docs/FIELD-REPORT.md`, `README.md`,
  `config/umi-cpufreq.config` e `tools/config-audit.py`.
- Stesse modifiche applicate anche alla copia `bingo/umi-mainline`.

## Snapshot

`snapshots/fixes-20261221-cpufreq-default.patch` — 230.834 byte, SHA-256
`9FE96DCEBDD85B3681F85A5C3D818C1A240A64E5868F7655438E2E56DA3AD896`,
63 file, +2450/-851.
