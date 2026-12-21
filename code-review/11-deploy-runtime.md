<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# 11 — deploy sul device, initramfs, tuning di runtime
Scope: 29 file del task + doc pertinenti. Solo lettura. ALTA=rompe/promessa falsa; MEDIA=fallisce in silenzio; BASSA=incoerenza/doc.

## ALTA
1. `config/umi.config:386-388` — solo CS35L41=m, manca `CONFIG_SND_SOC_SM8250`. Se il defconfig non lo abilita, `modprobe snd-soc-sm8250` (`deploy/umi-audio-init.sh:41,53`) fallisce sempre, card mai creata. Fix: dichiarare il simbolo (nome da `sound/soc/qcom/Kconfig`) e verificare con `grep SND_SOC_SM8250 out/.config`.
2. `deploy/umi-audio-init.sh:19-20`+`.service:9-10` (100/100) vs `deploy/ucm2/Xiaomi/umi/HiFi.conf:30-33` (913/20=max): AUDIO.md:135-144,271-279 e deploy/README.md:78-80 dicono che vince l'UCM (PulseAudio lo riapplica). Due fonti si contraddicono; chi abbassa solo lo script non ottiene nulla. Fix: un'unica fonte (UCM), script senza volumi o valori allineati+commenti corretti (HiFi r.26 chiama 20 "overdrive", AUDIO.md lo chiama normale su Samsung).
3. `deploy/umi-charge-limit.service:7` → `/usr/local/sbin/umi-charge-limit`, ma nessun file installa `deploy/umi-charge-limit` lì (audio ce l'ha in deploy/README.md:62). Timer su binario assente = fallimento silenzioso ogni 60s, batteria al 100% 24/7. Fix: installare anche lo script e documentarlo.
4. `deploy/umi-charge-limit:21-25` — isteresi 80/70 senza leggere `charging_enabled`: in banda 70-80 non scrive nulla; se firmware/boot precedente lascia carica ON, sale a 100% prima di intervenire. Non è un limitatore a soglia come promette SYSTEM-INTEGRATION.md:134. Fix: in banda leggere lo stato e tenere 0 se era spento (`cat "$CHARGER"`).

## MEDIA
5. `deploy/attendi_orologio.sh:14,21` — gate `year>=2025`+route, nessun controllo NTP (`NTPSynchronized`); a timeout esce 0 come successo. Con clock errato ≥2025 i servizi TLS partono con cert "not yet valid". (Il 200s dichiarato in SYSTEM-INTEGRATION.md:31 torna: 100×2s.) Fix: richiedere NTP ok o log esplicito a timeout.
6. `deploy/umi-audio-init.sh:18,77,83,88` — `CARD=0` hardcoded, errori solo loggati, exit sempre 0 (r.69,93). Se un'altra card è indice 0, i cset vanno altrove in silenzio; il commento r.11 ("by name, never numid") non copre l'indice. Fix: risolvere indice da `/proc/asound/cards` (o `amixer -c sm8250`).
7. `deploy/install-audio-firmware.sh:27-37` — glob `adsp.*` non verificato: se non matcha resta letterale, FW parziale senza rollback, e "installed N" conta i tentativi. Fix: pre-check `adsp.mdt`+`b00`, contare solo successi.
8. `deploy/umi-wifi-powersave.timer:9` — one-shot a 120s, `RemainAfterExit`: se wlan0 non esiste ancora, `iw` fallisce e non ritenta mai → power_save ON, link morto in idle. Fix: `OnUnitActiveSec` ripetuto/`Restart=on-failure` + check `[ -d /sys/class/net/wlan0 ]`.
9. `deploy/umi-wpa-late.service:10` — `sleep 10` fisso poi dhcpcd, senza poll `wpa_state=COMPLETED`: associazione lenta = dhcpcd senza link, WiFi "su" senza IP. Fix: polling wpa_cli con timeout.
10. `scripts/fetch-busybox.sh:11-12,20-21` — `--allow-untrusted`+`|| true`: repo compromesso/download troncato → busybox non verificato senza allarme; fallback lascia `/tmp/armroot` incompleto. Fix: hash/firma o almeno eseguire il binario prima dell'OK.
11. `scripts/enable-pstore-blk.sh:30-36` — la sed di rimozione toglie solo `blkdev=`, non `best_effort`/`kmsg_size`: ogni run duplica parametri in CMDLINE. Fix: rimuovere tutti e tre.
12. `scripts/set-console-path.sh:30-36` — simplefb disabilita solo SIMPLEDRM, lascia `CONFIG_DRM_MSM=y` (umi.config:93): percorso "senza DRM" (r.16-20) vanificato. Fix: disabilitare anche MSM/panel in simplefb o correggere la promessa.
13. `scripts/install-rust.sh:35-44` — esegue rustup scaricato senza verifica; PATH solo di sessione ma presentato come permanente (r.64-66). `scripts/rust-check.sh:42` usa `O=out` hardcoded. Fix: checksum rustup, export persistenti/documentate.

## BASSA
14. `initramfs/init:15` promette "mass storage" ma r.354-356 lo rimuove; titolo r.252 corretto. Fix: allineare r.15.
15. `initramfs/init:130,232-234` — `$((sz/2))` è KiB (settori 512B) ma r.233 lo etichetta MiB e il guard `-le 64` è su KiB: una log-partition da 2MiB (2048KiB) viene rifiutata (r.240). Fix: `/2048` per i MiB. Difetto certo, verificabile dal codice.
16. `deploy/ssh-config.example:6,22` — `192.168.1.253` hardcoded (IP DHCP corrente): copiato verbatim muore al cambio lease. Fix: commento esplicito/mDNS.
17. `config/umi.config:31-32,319` vs r.333-335 e CPU-FREQ.md:71 — il default ha già CPR/CPUFREQ_HW/PSCI_CPUIDLE attivi ma commenti/doc li dichiarano OFF/opt-in (umi-later.config:19-20, umi-cpufreq.config). Vince l'ordine di merge, non la doc. Fix: una sola verità.
18. Doc↔codice: AUDIO.md:136,141-144 promette 42%/60% (né script 100/100 né UCM 913/20); AUDIO.md:32 riga duplicata; `install-wifi.sh:95` "90s after boot" non chiarisce che a runtime il servizio va avviato a mano.

## Da verificare
- `CONFIG_SND_SOC_SM8250` già attivo da defconfig? → `grep SND_SOC_SM8250 out/.config`.
- Nome reale fuel-gauge: charge-limit cerca `qcom-battery` (r.11), BATTERY.md:57 attende `battery/pm8150b-charger`.
- Sufficienza di `sleep 10` wpa su cold boot lento; `amixer -c sm8250` supportato?
- Backlight initramfs r.204-221: `[ -n "$MAXB" ]` copre il vuoto, ma il ritorno a DEFB dopo lo 0 va provato sul device.

## Pulite
- `deploy/install-wifi.sh`: `set -eu`, validazioni r.30-40, 0600 r.78, prereq r.42-49 — solido.
- `umi-wpa-late` ordine wpa→sleep→dhcp coerente con WIFI-WORKAROUND.md (difetto solo r.9).
- `scripts/remove-beacon.sh`, `collect-facts.sh`, `rust-check.sh`, `config/umi-cpufreq.config`: nessun difetto rilevante oltre ai punti sopra; `set -e`/`set -u` presenti.
