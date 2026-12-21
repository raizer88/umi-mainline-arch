# Fix Wi-Fi — GPIO80 riservato blocca PCIe0 (21/12/2026)

## Sintomo

Dopo il boot r6 (`out/NewPC`, 21/12 18:08): `wlan0` assente, `umi-wpa-late.service`
in failed dopo 90 s (`wpa_supplicant@wlan0` non trovava l'interfaccia), Chromium
senza rete.

```
sm8250-pinctrl f100000.pinctrl: error -EINVAL: pin-80 (1c00000.pcie)
sm8250-pinctrl f100000.pinctrl: error -EINVAL: could not request pin 80 (GPIO_80) from group gpio80
qcom-pcie 1c00000.pcie: Error applying setting, reverse things back
```

`ls /sys/bus/pci/devices` vuoto; `lsmod` senza `ath11k`.

## Causa

In `dts/sm8250-xiaomi-umi-wifi.dts` la riscrittura di `gpio-reserved-ranges`
riservava `<80 1>`. Ma `pcie0_default_state` (in `sm8250.dtsi`, referenziato da
`pcie0` con `pinctrl-0`) usa proprio `gpio80` con `function = "pci_e0"` (CLKREQ#).
Il pinctrl non può richiedere un pin riservato, quindi il probe PCIe fallisce.

## Modifica

In `dts/sm8250-xiaomi-umi-wifi.dts` (anche nella copia `bingo/umi-mainline`):
rimosso `<80 1>` da `gpio-reserved-ranges`; commento aggiornato (79-81 liberi:
PERST#, CLKREQ#, WAKE#). Gli altri range restano invariati. Nessuna modifica a
kernel, config o unità.

## Verifica

- `scripts/dtb-only.sh`: tre DTB ricostruiti; wifi DTB 200376 byte (prima 200384).
  DTB decodificato: range senza `0x50 0x01` (80).
- `tools/pack-umi.py --dtb out/sm8250-xiaomi-umi-wifi.dtb --name wifi-pin80`:
  `out/boot-umi-wifi-pin80.img`, 16.330.752 byte, SHA-256
  `47A7942326CA2C5C710EF1F9D6EBD54D3330287774BE3577E1E3B6839AB94CFD`,
  autocheck OK.
- `fastboot boot out/boot-umi-wifi-pin80.img` (21/12): PCIe
  `Gen.2 x1 link up`, `LTSSM state=0x11`; `ath11k_pci 0000:01:00.0` QCA6390;
  `wlan0` UP con MAC 00:03:7f:12:a4:a4.
- `umi-wpa-late.service`, `wpa_supplicant@wlan0`, `dhcpcd@wlan0` attivi.
  `wpa_state=COMPLETED`, `key_mgmt=SAE`, `freq=5745`, IP 192.168.1.250/24,
  default via 192.168.1.1; ping 1.1.1.1 0% loss; DNS ok; HTTPS archlinux.org 200.

## Stato

Non committato. Snapshot cumulativo aggiornato:
`snapshots/fixes-20261221-wifi-gpio80.patch`.
