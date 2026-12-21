#!/bin/sh
# SPDX-License-Identifier: CC0-1.0
# umi-audio-init.sh — bring the Mi 10 sound card up.
#
# The q6 components are not reliably auto-loaded by modalias, so the card defers
# once and never retries. Loading them explicitly and opening the
# MultiMedia1 -> TERT_MI2S_RX route gives a working card.
#
# CS35L41 levels are NOT set here: the UCM verb (deploy/ucm2/Xiaomi/umi/HiFi.conf)
# is the single source of truth for them, and PulseAudio re-applies it on every
# device open, so anything written here would be overwritten anyway.
#
# Controls are addressed by name, never by numid: numids shift when the card is
# rebuilt.
#
#   sh deploy/umi-audio-init.sh            # apply; fails if modprobe or the card is missing
#   ALLOW_NO_CARD=1 sh ...                 # a missing card is not an error
set -u

CARD=${CARD:-}
ALLOW_NO_CARD=${ALLOW_NO_CARD:-0}

log() { echo "umi-audio: $*" >&2; }

# The unit is oneshot: a failed modprobe has to turn it red, not pass silently.
if ! command -v modprobe >/dev/null 2>&1; then
	if [ "$ALLOW_NO_CARD" = 1 ]; then
		log "modprobe not found; ALLOW_NO_CARD=1, nothing to do"
		exit 0
	fi
	log "modprobe not found"
	exit 1
fi

# ---- modules ---------------------------------------------------------------
# remoteproc first: it needs pd-mapper's domains before the q6 dais can attach.
fail=0
for m in qcom_pd_mapper qcom_q6v5_pas; do
	modprobe "$m" 2>/dev/null || { log "modprobe $m failed"; fail=1; }
done

# Wait for the ADSP; the audio topology is loaded by the remoteproc.
i=0
while [ "$i" -lt 50 ]; do
	state=$(cat /sys/class/remoteproc/remoteproc*/state 2>/dev/null | head -1)
	[ "$state" = "running" ] && break
	sleep 0.2
	i=$((i + 1))
done
[ "${state:-}" = "running" ] || log "ADSP not running (state=${state:-none})"

for m in q6core q6afe q6afe-dai q6afe-clocks q6asm q6asm-dai q6adm q6routing \
	 snd-soc-cs35l41-i2c snd-soc-sm8250; do
	modprobe "$m" 2>/dev/null || { log "modprobe $m failed"; fail=1; }
done
[ "$fail" -eq 0 ] || [ "$ALLOW_NO_CARD" = 1 ] || exit 1

# The ADSP reports "running" before it has registered its APR services, and the
# sound card binds only once the q6 DAIs have names. Without this the card probe
# fails with "snd-sm8250: MultiMedia1: error getting cpu dai name", and because
# the card node has no status property nothing retries it later: the boot ends
# with no sound card at all. Reload the machine driver until the card appears.
i=0
while [ "$i" -lt 40 ]; do
	grep -q "sm8250" /proc/asound/cards 2>/dev/null && break
	modprobe -r snd-soc-sm8250 2>/dev/null
	modprobe snd-soc-sm8250 2>/dev/null
	sleep 0.25
	i=$((i + 1))
done

# ---- sound card ------------------------------------------------------------
i=0
while [ "$i" -lt 50 ]; do
	grep -q "sm8250" "/proc/asound/cards" 2>/dev/null && break
	sleep 0.2
	i=$((i + 1))
done

if ! grep -q "sm8250" "/proc/asound/cards" 2>/dev/null; then
	if [ "$ALLOW_NO_CARD" = 1 ]; then
		log "no sm8250 card; ALLOW_NO_CARD=1, exiting clean"
		exit 0
	fi
	log "no sm8250 card; giving up"
	exit 1
fi

# The card index comes from /proc/asound/cards: another card (USB, HDMI, ...)
# can take index 0, and the csets would then quietly target the wrong device.
# $CARD still wins when set, so the value can be forced for a one-off run.
if [ -z "$CARD" ]; then
	CARD=$(sed -n 's/^[[:space:]]*\([0-9]\{1,\}\)[[:space:]]*\[[^]]*\]:[[:space:]]*sm8250[[:space:]]*-.*/\1/p' \
		/proc/asound/cards 2>/dev/null | head -1)
fi
if [ -z "$CARD" ]; then
	log "sm8250 card present but its index is unreadable; giving up"
	exit 1
fi

# ---- routing ---------------------------------------------------------------
# Frontend MultiMedia1 has no backend until this route is on. Note the name
# order is inverted compared with the TX controls:
#   RX: "<port> Audio Mixer MultiMediaN"
#   TX: "MultiMediaN Mixer <port>"
amixer -c "$CARD" -q sset 'TERT_MI2S_RX Audio Mixer MultiMedia1' on 2>/dev/null ||
	{ log "route TERT_MI2S_RX -> MultiMedia1 not set (card $CARD)"; exit 1; }

log "ready (card $CARD; CS35L41 levels come from the UCM verb)"
exit 0
