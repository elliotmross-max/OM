#!/bin/bash
# Installs OM Drums 0.7.2 on Move over Wi-Fi, then restarts Move.  Only this module is changed.
cd "$(dirname "$0")" || exit 1
notices=true
install() {
  ssh ableton@move.local 'free=$(df -k /data/UserData | awk "NR==2{print \$4}"); echo "Free space on Move: $((free/1024)) MB"; [ "$free" -gt 300000 ] || { echo "Not enough space: 300 MB needed"; exit 1; }' &&
  scp om_drums-0.7.2.tar.gz ableton@move.local:/data/UserData/ &&
  ssh ableton@move.local 'set -e
M=/data/UserData/schwung/modules/sound_generators
mkdir -p $M /data/UserData/om-new
tar -xzf /data/UserData/om_drums-0.7.2.tar.gz -C /data/UserData/om-new
rm /data/UserData/om_drums-0.7.2.tar.gz
rm -rf /data/UserData/om_drums-before-*
if [ -d $M/om_drums ]; then mv $M/om_drums /data/UserData/om_drums-before-0.7.2; fi
mv /data/UserData/om-new/om_drums $M/om_drums
rmdir /data/UserData/om-new' &&
  ssh ableton@move.local "$notices; sh /data/UserData/schwung/restart-move.sh"
}
if install; then echo "Done. Move is restarting."; else echo "Install FAILED - copy the lines above."; fi
read -r -p "Press Return to close."
