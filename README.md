# OM for Ableton Move

By **Moongriffin**. Three [Schwung](https://github.com/charlesvestal/schwung) modules. Web page: https://elliotmross-max.github.io/OM/

| Module | What is in it |
|---|---|
| OM Instruments | 95 instruments |
| OM Drums | 24 kits and drum engines |
| OM FX | 137 effects |

## Install

Any computer works: Windows, macOS or Linux. Each module is separate, so take only what you want.

You need Move with Schwung installed, on the same Wi-Fi as the computer, and the computer's SSH key added at http://move.local/development/ssh.

1. Download the module's `.tar.gz` from [Releases](../../releases).
2. Open a terminal (PowerShell on Windows) in the folder that holds the download.
3. Run the two commands for that module. Change `0.7.4` if your file has another version.

**OM Instruments**

```
scp om_instruments-0.7.4.tar.gz ableton@move.local:/data/UserData/
ssh ableton@move.local "mkdir -p /data/UserData/om-new /data/UserData/schwung/modules/sound_generators && tar -xzf /data/UserData/om_instruments-0.7.4.tar.gz -C /data/UserData/om-new && rm -rf /data/UserData/schwung/modules/sound_generators/om_instruments && mv /data/UserData/om-new/om_instruments /data/UserData/schwung/modules/sound_generators/ && rm /data/UserData/om_instruments-0.7.4.tar.gz && sh /data/UserData/schwung/restart-move.sh"
```

**OM Drums**

```
scp om_drums-0.7.4.tar.gz ableton@move.local:/data/UserData/
ssh ableton@move.local "mkdir -p /data/UserData/om-new /data/UserData/schwung/modules/sound_generators && tar -xzf /data/UserData/om_drums-0.7.4.tar.gz -C /data/UserData/om-new && rm -rf /data/UserData/schwung/modules/sound_generators/om_drums && mv /data/UserData/om-new/om_drums /data/UserData/schwung/modules/sound_generators/ && rm /data/UserData/om_drums-0.7.4.tar.gz && sh /data/UserData/schwung/restart-move.sh"
```

**OM FX**

```
scp om_fx-0.7.4.tar.gz ableton@move.local:/data/UserData/
ssh ableton@move.local "mkdir -p /data/UserData/om-new /data/UserData/schwung/modules/audio_fx && tar -xzf /data/UserData/om_fx-0.7.4.tar.gz -C /data/UserData/om-new && rm -rf /data/UserData/schwung/modules/audio_fx/om_fx && mv /data/UserData/om-new/om_fx /data/UserData/schwung/modules/audio_fx/ && rm /data/UserData/om_fx-0.7.4.tar.gz && sh /data/UserData/schwung/restart-move.sh"
```

Move restarts on its own. Free space needed: about 800 MB for Instruments, 300 MB each for Drums and FX.

## In the browser

Each module has its own page, with a sound browser and every control, in Schwung's Remote UI: http://move.local:7700/remote-ui

## Good to know

- Ampz is included as Amp and Cab, with its cleaner amps only.
- A CPU ceiling protects Move: a heavy instrument drops its oldest notes, a heavy effect passes the dry signal. Some maximum settings will reach it.
- Move checks over Wi-Fi for new GreasyCratez engines and shows a small notice. To turn it off: `ssh ableton@move.local "touch /data/UserData/schwung/om-updates-off"`
- Testing was done in an ARM emulator, not on every sound on a real Move.

## Credits

The sound engines are by their original authors. See [CREDITS.md](CREDITS.md). The names, grouping, presets and Move host are Moongriffin's.
