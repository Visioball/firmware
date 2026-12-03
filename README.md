# Visioball: firmware

Visioball is a ball for people who are blind or visually impaired, developed
for Koninklijke Visio. The ball makes sound so people can locate it and hear
how it moves. Lights provide visual feedback as well.

This folder contains the **firmware**: the software that runs on the
electronics inside the ball. The app used to control the ball is a separate
project.

## Find your way

| I want to... | Go to |
|---|---|
| Understand what the ball does | [How the ball works](#how-the-ball-works) |
| Put new software on the ball | [Get ready](#get-ready) and [upload to the ball](#upload-to-the-ball) |
| Solve a problem | [Troubleshooting](#troubleshooting) |
| Read technical details | [Technical reference](docs/TECHNICAL-REFERENCE.md) |

## How the ball works

1. A motion sensor measures how the ball turns and moves.
2. The firmware uses those measurements to control the sound and lights.
3. The app connects through Bluetooth. You can use it to change the sound,
   volume and light settings.
4. The ball can also play sounds for events such as connecting, charging or
   a low battery.

Regular playback starts muted. Turn it on in the app and start at a low volume.
The ball can go to sleep after a period without movement; moving it wakes it
up again.

The ball uses an **ESP32-S3-DevKitC-1 N32R16**. The other board settings in
this project are for prototypes without complete hardware; do not use them
for this ball.

## Get ready

Follow these steps if you want to update the software on the ball. You do not
need to upload anything for normal use.

1. Install [Visual Studio Code](https://code.visualstudio.com/) and open
   this firmware project folder using **File > Open Folder**.
2. Open **Extensions** in the sidebar, search for **PlatformIO IDE** and
   install it. Wait for the installation to finish.
3. Open the command palette with **Ctrl+Shift+P**, search for
   **PlatformIO: New Terminal** and open it. Run the commands below one at a
   time in that terminal: paste each line and press **Enter**.
4. If you plan to use OTA, first run this command while connected to the
   internet. It builds the firmware and downloads the required components
   before you switch to the ball's Wi-Fi network:

   ```powershell
   pio run -e esp32-s3-devkitc1-n32r16-ota
   ```

   Wait for **SUCCESS**. For USB, the required components are downloaded
   automatically during the first upload.

PlatformIO builds the code and puts it on the ball. The first run may take a
few minutes. After each command, wait for **SUCCESS**; **FAILED** means the
step did not complete.

## Upload to the ball

Choose **USB** for the first installation or if a wireless update does not
work. Choose **OTA** to update a ball that already has working OTA firmware.
For a first installation, upload both the firmware and the sound files.

### Using USB

1. Connect the computer to the N32R16's **USB/UART connector** inside the
   ball. Use a USB cable that transfers data, not a charge-only cable.
2. Open the PlatformIO terminal as described above. Close any serial monitor
   before uploading.
3. Upload the firmware:

   ```powershell
   pio run -e esp32-s3-devkitc1-n32r16 -t upload
   ```

4. Wait for **SUCCESS**. For a first installation, or when the sound files
   have changed, also upload the files:

   ```powershell
   pio run -e esp32-s3-devkitc1-n32r16 -t uploadfs
   ```

   The files come from the [data](data/) folder. This step replaces the
   existing sound files on the ball.
5. If you uploaded the files, wait for **SUCCESS** again. Let the ball
   restart, connect the app and check the sound and lights.

### Wirelessly using OTA

**OTA** means the new software is sent over Wi-Fi. The computer connects
directly to the ball; you do not need your own Wi-Fi network for the upload.

1. Make sure the current firmware supports OTA. The required memory layout
   must be installed via **USB** the first time.
2. Connect the **ball's charger** and keep it connected throughout the
   update. The ball must detect the charger; a USB cable to the USB/UART
   connector alone does not necessarily do this.
3. Connect the computer to the Wi-Fi network **VISIOBALL_OTA**. This network
   has no password and usually has no internet access. Only use it in a
   trusted environment.
4. Open the PlatformIO terminal and upload the firmware:

   ```powershell
   pio run -e esp32-s3-devkitc1-n32r16-ota -t upload
   ```

5. Wait for **SUCCESS** and for the ball to restart. Reconnect the computer
   to `VISIOBALL_OTA` if needed. Only if the sound files in [data](data/) have
   changed, upload those too:

   ```powershell
   pio run -e esp32-s3-devkitc1-n32r16-ota -t uploadfsota
   ```

   Wait for **SUCCESS** again. The existing sound files are replaced; do not
   interrupt power during this step.
6. Let the ball restart. You can then reconnect the computer to its usual
   Wi-Fi network. Connect the app to the ball and check the sound and lights.

The OTA network remains available for about 60 seconds after disconnecting
the charger. For a reliable update, keep the charger connected until all
uploads are complete.

## Troubleshooting

| Problem | Try this |
|---|---|
| The computer cannot see the ball over USB | Check the USB/UART connector and try a USB data cable. Close the serial monitor and try again. |
| `VISIOBALL_OTA` does not appear | Connect the charger, move the ball to wake it and wait a moment. Check that OTA firmware is already installed; otherwise install it via USB first. |
| The OTA upload fails | Check that the computer stays connected to `VISIOBALL_OTA` and the charger stays connected. Try again or use USB. |
| PlatformIO needs to download something but has no internet | Connect to the internet first and let PlatformIO download the required components. Then reconnect to `VISIOBALL_OTA`. |
| There is no regular playback sound | Connect the app, turn on playback and check the volume. For a first installation, also check that the sound files were uploaded. |

If you see **FAILED**, read the error in the terminal and ask someone with
technical knowledge for help if needed. An upload is only successful when
PlatformIO reports **SUCCESS**.

## More information

- [Technical reference](docs/TECHNICAL-REFERENCE.md): hardware, settings,
  Bluetooth protocol and tests.
- [Class diagrams](docs/class-diagrams/): diagrams of the firmware structure.
- [Start the demo](docs/DEMO2_README.md): instructions for the separate app
  and server in the demo setup (in Dutch).
