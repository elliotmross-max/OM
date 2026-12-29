#!/bin/bash
# Installs OM Instruments 0.7.2 on Move over Wi-Fi, then restarts Move.  Only this module is changed.
cd "$(dirname "$0")" || exit 1
echo "Show a small notice on Move when new GreasyCratez engines are published? (Move checks over Wi-Fi.)"
read -r -p "Turn update notices on? [Y/n] " answer
case "$answer" in [nN]*) notices="touch /data/UserData/schwung/om-updates-off";; *) notices="rm -f /data/UserData/schwung/om-updates-off";; esac
install() {
  ssh ableton@move.local 'free=$(df -k /data/UserData | awk "NR==2{print \$4}"); echo "Free space on Move: $((free/1024)) MB"; [ "$free" -gt 800000 ] || { echo "Not enough space: 800 MB needed"; exit 1; }' &&
  scp om_instruments-0.7.2.tar.gz ableton@move.local:/data/UserData/ &&
  ssh ableton@move.local 'set -e
M=/data/UserData/schwung/modules/sound_generators
mkdir -p $M /data/UserData/om-new
tar -xzf /data/UserData/om_instruments-0.7.2.tar.gz -C /data/UserData/om-new
rm /data/UserData/om_instruments-0.7.2.tar.gz
rm -rf /data/UserData/om_instruments-before-*
if [ -d $M/om_instruments ]; then mv $M/om_instruments /data/UserData/om_instruments-before-0.7.2; fi
mv /data/UserData/om-new/om_instruments $M/om_instruments
rmdir /data/UserData/om-new' &&
  ssh ableton@move.local "$notices; sh /data/UserData/schwung/restart-move.sh"
}
if install; then echo "Done. Move is restarting."; else echo "Install FAILED - copy the lines above."; fi
read -r -p "Press Return to close."
