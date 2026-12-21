<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Deploy files

Installables for the subsystems that need more than a DTS node: WiFi
(QCA6390 workaround, [`docs/WIFI-WORKAROUND.md`](../docs/WIFI-WORKAROUND.md)),
audio ([`docs/AUDIO.md`](../docs/AUDIO.md)) and charge control
([`docs/CHARGE-CONTROL.md`](../docs/CHARGE-CONTROL.md)).

| File | Purpose |
|---|---|
| `wpa_supplicant-wlan0.conf.example` | template; fill SSID/BSSID/freq/passphrase |
| `umi-wpa-late.service` | starts `wpa_supplicant@wlan0`, then `dhcpcd@wlan0` |
| `umi-wpa-late.timer` | fires 90 s after boot |
| `umi-wifi-powersave.service` | `iw dev wlan0 set power_save off` (see below) |
| `umi-wifi-powersave.timer` | fires 120 s after boot |
| `install-wifi.sh` | installs the config/units and disables early WiFi |

## Quick install

On the phone, as root:

```sh
# 1. Get the BSSID/frequency while the AP is visible.
ip link set wlan0 up
iw dev wlan0 scan | grep -B14 'SSID: <SSID>'

# 2. Install. WPA3-SAE:
sh deploy/install-wifi.sh '<SSID>' '<AA:BB:CC:DD:EE:FF>' 5200 '<PASSPHRASE>' SAE
# WPA2:
sh deploy/install-wifi.sh '<SSID>' '<AA:BB:CC:DD:EE:FF>' 2412 '<PASSPHRASE>' PSK

# 3. Test without rebooting.
systemctl start umi-wpa-late.service
sleep 15
wpa_cli -i wlan0 status
ping -c 3 www.google.it
```

On reboot, WiFi comes up about 90 s after power-on. This is deliberate: `wlan0`
and the ath11k firmware are not ready before that, and starting the supplicant
too early triggers the ath11k scan-abort hang.

**Do not enable** `wpa_supplicant@wlan0` or `dhcpcd@wlan0` at boot, and do not
unmask `iwd`/use `iwctl` on this firmware. The late timer is the only supported
path in this branch.

The passphrase lives only in `/etc/wpa_supplicant/wpa_supplicant-wlan0.conf`
(0600 root). Do not commit that file.

## Audio

| File | Purpose |
|---|---|
| `umi-audio-init.sh` | loads the q6 modules, opens the MultiMedia1 route |
| `umi-audio-init.service` | runs the above at boot |
| `ucm2/sm8250/Xiaomi Mi 10.conf` | UCM card file, installed under the **driver** name |
| `ucm2/Xiaomi/umi/HiFi.conf` | UCM use case; carries the amp levels |
| `pulse/99-umi.conf` | PulseAudio: default sink, volume |

Install, as root:

```sh
install -m755 deploy/umi-audio-init.sh /usr/local/sbin/umi-audio-init
install -m644 deploy/umi-audio-init.service /etc/systemd/system/
install -Dm644 deploy/ucm2/sm8250/'Xiaomi Mi 10.conf'     /usr/share/alsa/ucm2/conf.d/sm8250/'Xiaomi Mi 10.conf'
install -Dm644 deploy/ucm2/Xiaomi/umi/HiFi.conf     /usr/share/alsa/ucm2/Xiaomi/umi/HiFi.conf
install -Dm644 deploy/pulse/99-umi.conf     ~umi/.config/pulse/default.pa.d/99-umi.conf
chown -R umi:umi ~umi/.config/pulse
systemctl daemon-reload && systemctl enable --now umi-audio-init
```

**The stack is PulseAudio, not PipeWire.** PipeWire crackles permanently on
this board in every configuration tried; `docs/AUDIO.md` has the measurements.
`pipewire-audio` must be removed and `pulseaudio`/`pulseaudio-alsa` installed,
with `pulseaudio.service` and `pulseaudio.socket` enabled per user. `pipewire`,
`wireplumber` and `libpipewire` stay installed because Plasma requires them,
but nothing starts them.

**Amp levels live in the UCM**, not in the init script: PulseAudio reapplies
them every time it opens the card, so `amixer cset` does not survive a restart.
Change `ucm2/Xiaomi/umi/HiFi.conf` to move them.

## Charge control

| File | Purpose |
|---|---|
| `umi-charge-trickle` | keeps the battery in the 70–90 % band, pulsing charging 10 s / 60 s |
| `umi-charge-trickle.service` | oneshot, `TimeoutStartSec=5` |
| `umi-charge-trickle.timer` | fires 20 s after boot, then every 2 s |

Install, as root:

```sh
install -m755 deploy/umi-charge-trickle         /usr/local/sbin/umi-charge-trickle
install -m644 deploy/umi-charge-trickle.service /etc/systemd/system/
install -m644 deploy/umi-charge-trickle.timer   /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now umi-charge-trickle.timer
```

Why a duty cycle instead of a charge cut-off, the measurements behind it, and how
to verify the result are in [`docs/CHARGE-CONTROL.md`](../docs/CHARGE-CONTROL.md).

**Do not install this together with the old `umi-charge-limit` units** (removed
from this directory, still in git history): both write
`charging_enabled` with different thresholds and intervals, and the last writer
wins. `install -m644` is also not a typo — see the `203/EXEC` trap in
`docs/SYSTEM-INTEGRATION.md` §3.

## SSH keys and host aliases

The phone uses public-key authentication for both `root` and `umi`. The
effective `/etc/ssh/sshd_config.d/10-umi.conf` is:

```
PubkeyAuthentication yes
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin prohibit-password
```

The public key is the same for both accounts; the private key stays on the
Windows host at `C:/Users/panza/.ssh/umi_ed25519`. Append
`deploy/ssh-config.example` to `C:\Users\panza\.ssh\config` (outside the
agent's write scope) and replace `<IP-DI-UMI>` with the phone's current LAN
IP, or reserve that address in the router's DHCP server. Then test:

```sh
ssh umi
ssh umi-user
```

`deploy/ssh-config.example` contains the `Host` blocks for
`umi`/`umi-usb` (root) and `umi-user`/`umi-user-usb` (`umi`). The WiFi
address is the reliable path; `usb0` is `192.168.42.1`.
For mDNS instead of the IP, install `avahi` and `nss-mdns` on the device and
an mDNS resolver on the PC; this repo does not set up either.
