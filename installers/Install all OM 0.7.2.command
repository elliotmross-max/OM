#!/bin/bash
# Installs all three OM modules 0.7.2, with update notices on, then restarts Move once.
cd "$(dirname "$0")" || exit 1
ssh ableton@move.local 'free=$(df -k /data/UserData | awk "NR==2{print \$4}"); echo "Free space on Move: $((free/1024)) MB"; [ "$free" -gt 1400000 ] || { echo "Not enough space: 1400 MB needed"; exit 1; }' &&
scp om_instruments-0.7.2.tar.gz om_drums-0.7.2.tar.gz om_fx-0.7.2.tar.gz ableton@move.local:/data/UserData/ &&
ssh ableton@move.local 'set -e
for pair in sound_generators/om_instruments sound_generators/om_drums audio_fx/om_fx; do
  id=${pair#*/}; M=/data/UserData/schwung/modules/${pair%/*}
  rm -rf /data/UserData/om-new; mkdir -p $M /data/UserData/om-new
  tar -xzf /data/UserData/$id-0.7.2.tar.gz -C /data/UserData/om-new
  rm /data/UserData/$id-0.7.2.tar.gz
  rm -rf /data/UserData/$id-before-*
  if [ -d $M/$id ]; then mv $M/$id /data/UserData/$id-before-0.7.2; fi
  mv /data/UserData/om-new/$id $M/$id
done
rmdir /data/UserData/om-new
rm -f /data/UserData/schwung/om-updates-off
sh /data/UserData/schwung/restart-move.sh' && echo "Done. Move is restarting." || echo "Install FAILED - copy the lines above."
read -r -p "Press Return to close."
