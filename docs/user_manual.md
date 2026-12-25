# DeepPulse User Manual

Device and configuration portal. DeepSea Developments. Stage: MVP, PCB v1.0 rev.A. Version v1.0.0, 25 December 2026.

## Revision History

| Version | Date | Stage / reference | Changes | Author |
|---|---|---|---|---|
| v1.0.0 | 2026-12-25 | MVP, PCB v1.0 rev.A, FW 0.4.4 | Initial release | DeepSea Developments |

## 1. Introduction

DeepPulse is a small device that signals phone notifications with an RGB LED and a buzzer and/or a vibration motor. Each app has its own color and pattern. This manual is for DSD team members who set up, use and test the device. It explains how to open the configuration portal and how to use every setting.

Terms used here: a rule is the color and pattern assigned to one app; rev.A is the current board revision; an active buzzer beeps by itself when powered. The portal and the app are in Spanish. This manual quotes screen labels exactly as they appear, in **bold**, followed by the English meaning when needed.

> **Verification status:** Verified on a board: iPhone notifications, direct Slack, over-the-air update, web installer. Not verified: the mobile app and its Bluetooth configuration channel, Android forwarding, guided phone pairing (firmware 0.4.4) on a real phone, two phones at the same time, and the redesigned portal on a phone screen.

## 2. Safety Information

- This is an MVP prototype. Do not treat it as a finished or certified product.
- Check battery polarity before connecting it to J4: pin 1 is GND (negative) and pin 2 is positive. The board has no reverse-polarity protection.
- The charger supplies up to 1 A. Use a protected LiPo battery of 1000 mAh or more.
- A standard computer USB port may only guarantee 500 mA. Prefer a USB power supply that can deliver 1 A or more for charging.
- Disconnect USB and the battery if the board or the battery gets hot, smells or swells.
- Connect only a small vibration motor to J2 (peak current below 150 mA).
- Do not touch the exposed board with metal objects while it is powered.

## 3. Description

*Figure 1 (pending): photo of the assembled DeepPulse device with LED, button and buzzer.*

The device receives notifications over Bluetooth Low Energy. It only receives which app sent the notification and its category, never the message content.

- **iPhone:** no app needed. The iPhone sends notifications directly.
- **Android:** needs the DeepPulse companion app to forward notifications.
- **Direct Slack (optional):** with home WiFi, the device receives Slack messages without the phone.

### 3.1 Device parts

| Part | Connector | Function |
|---|---|---|
| USB-C port | J3 | Power, battery charging, installation and console |
| Battery connector | J4 | LiPo battery |
| RGB LED (external) | J5 | Shows the app color and device status |
| Button (external) | J6 | Hold 3 s to open or close the portal |
| Buzzer or motor (external) | J2 | Sound or vibration |

*Figure 2 (pending): board with J2, J3, J4, J5 and J6 labelled.*

### 3.2 Status signals

| LED signal | Meaning |
|---|---|
| Red, green, blue, white in sequence at power-on | Start-up self-test |
| Blue, 2 short flashes | A phone connected (encrypted link) |
| Blue, 1 long flash, with sound or vibration | A new phone was paired |
| Red, 1 flash | A phone disconnected |
| Cyan, 3 flashes, with sound or vibration | Portal opened |
| Cyan, 1 long flash | Portal closed |
| App color and pattern | Notification (see 3.3) |

### 3.3 Default notification colors

| Rule in the portal | Triggered by | LED | Pattern |
|---|---|---|---|
| Llamadas (calls) | Incoming call | Red | 3 × 300 ms, repeated 3 times |
| WhatsApp | WhatsApp, WhatsApp Business | Green | 2 × 100 ms |
| Slack | Slack | Purple | 1 × 400 ms |
| Discord | Discord | Indigo | 3 × 60 ms |
| Messenger | Facebook Messenger | Light blue | 2 × 250 ms |
| Otras apps (other apps) | Any other notification | White | 1 × 50 ms |

Green and blue look dim on rev.A boards. This is a known hardware limitation.

## 4. Technical Specifications

| Characteristic | Description |
|---|---|
| Product | DeepPulse (DSD_DeepPulse_ESP v1.0 rev.A) |
| Module | ESP32-C3-WROOM-02-H4, 4 MB flash |
| Wireless | Bluetooth 5.0 LE; WiFi 2.4 GHz only |
| Power | USB-C 5 V or LiPo battery; 3.3 V internal regulator |
| Charger | MCP73833, up to 1 A |
| Outputs | RGB LED; buzzer or motor on J2 (second output on TP4 needs a hardware modification) |
| Board size | 30 × 30 mm |
| Firmware | 0.4.4 |
| Phones | Up to 2 connected at the same time |
| Battery level | Not measurable on rev.A; only charger status |
| Operating temperature, weight, battery model | Pending |
| IP rating and product certifications | None claimed |

## 5. Initial Setup

### 5.1 Power on, off and restart

1. Connect the LED to J5, the button to J6 and the buzzer or motor to J2.
2. Connect the battery to J4, or a USB-C cable to J3.
3. Wait for the red, green, blue and white sequence. The device is ready.

- **Power off:** disconnect USB and the battery. There is no power switch.
- **Restart:** in the portal, open **Sistema** and tap **Reiniciar**.

### 5.2 Pair an iPhone

1. On the iPhone, open **Settings > Bluetooth** and turn Bluetooth on.
2. Tap **DeepPulse** under Other Devices.
3. Accept the pairing request.
4. Allow DeepPulse to receive system notifications. The LED gives one long blue flash (new pairing). You can do these steps with the portal closed; section 6.5 shows the same steps guided inside the portal.
5. If no alerts arrive, tap the (i) next to DeepPulse and turn on **Share System Notifications**.

### 5.3 Pair an Android phone (not verified)

The app is a debug build (APK, the Android install file). Sign in to GitHub, open [the app workflow](https://github.com/Rodrigo6282/DeepPulse/actions/workflows/app.yml), select the latest successful run and, under Artifacts, download **deeppulse-app-debug-apk**. Allow Android to install apps from unknown sources. GitHub deletes the file after 30 days; use Run workflow to build it again.

1. Install the APK on the phone.
2. Open the app and tap **DeepPulse** in the list. Accept the pairing request. Do not pair from the Android Bluetooth settings.
3. Open the **Sistema** tab and turn on **Avisos de este teléfono** (alerts from this phone).
4. Grant notification access to DeepPulse when Android asks.
5. Return to the app and turn the switch on again if it is off.

### 5.4 Check that it works

1. Open the portal (see 6.1).
2. On the **Inicio** tab, tap **Probar aviso** (test alert). The LED and buzzer play the first enabled rule.
3. Send yourself a message from another account. The LED shows the app color.

## 6. Configuration Portal

The portal is a web page served by the device on its own WiFi network. It needs no internet and no app.

### 6.1 Open the portal

1. Hold the button for 3 seconds. The LED flashes cyan 3 times.
2. On a phone or computer, join the WiFi network **DeepPulse-XXXX**. XXXX is unique to each board.
3. Enter the password **deeppulse** (default).
4. Wait for the page to open. If it does not, browse to **http://192.168.4.1**.

If the phone warns that the network has no internet, stay connected. At most 2 clients can join the portal network.

> **Change the default password:** The default password is public. Change it in Sistema > Red del portal on every device you hand to someone else.

### 6.2 Close the portal

- Tap **Sistema > Cerrar portal**, or hold the button 3 seconds again. The LED gives 1 long cyan flash.
- The portal also closes after 10 minutes without page activity. An open, visible page counts as activity.
- Bluetooth keeps working while the portal is open.

### 6.3 Saving changes

Switches, sliders and selectors save immediately. The app editor, WiFi, Slack token and portal password have their own save button. Settings survive restarts. The bottom bar has five tabs: **Inicio** (home), **Apps**, **Aviso** (alerts), **Conexión** (connection) and **Sistema** (system).

### 6.4 Inicio: status

This tab shows enabled apps, the test button, charger status, connected phone, WiFi, Slack, firmware and quiet hours. Tap a tile to go to its settings.

<img src="img/user_manual/home.png" width="320" alt="Figure 3. Portal home tab (simulated data).">

*Figure 3. Portal home tab (simulated data).*

### 6.5 Pair a phone from the portal

1. Tap **Vincula tu teléfono** on Inicio (shown when no phone is connected), or **Sistema > Vincular un teléfono**.
2. Choose **iPhone** or **Android**.
3. Follow the steps on screen. The status changes when the phone connects.
4. Tap **Probar aviso**.

<img src="img/user_manual/pair.png" width="320" alt="Figure 4. Guided pairing (simulated data).">

*Figure 4. Guided pairing (simulated data).*

### 6.6 Apps: colors and patterns

<img src="img/user_manual/apps.png" width="320" alt="Figure 5. Apps tab (simulated data).">

*Figure 5. Apps tab (simulated data).*

1. Open **Apps**. Use a switch to enable or disable a rule.
2. Tap a rule to edit it.
3. Pick a **Color** from the palette, or the multicolor circle for any other color.
4. Pick a **Ritmo** (rhythm): Suave (1 short), Doble (2), Triple (3 fast), Largo (1 second) or Insistente (repeats 3 times).
5. Optional: under **Ajuste fino** (fine tuning), set beeps (1–10), duration and pause (20–2000 ms) and repeats (1–5).
6. Tap **Probar** (test). This also saves the rule, so your changes stay even if you do not tap Guardar.
7. Tap **Guardar** (save) to save and close. Tapping outside the panel closes it and discards changes not yet tested or saved.

<img src="img/user_manual/editor.png" width="320" alt="Figure 6. Rule editor (simulated data).">

*Figure 6. Rule editor (simulated data).*

### 6.7 Aviso: light, sound, vibration and quiet hours

| Setting | What it does | Default |
|---|---|---|
| Brillo del LED | LED brightness, 5–100 % | 100 % |
| Sonido / Volumen | Buzzer on or off; 10–100 % | On, 100 % |
| Vibración / Intensidad | Motor on or off; 10–100 % | On, 80 % |
| Horario de silencio | Between the two hours, only the LED works | Off (22:00–07:00) |
| Poner en hora | Copies the time from your phone or computer | — |
| Qué hay conectado J2 / TP4 | Buzzer, motor or nothing on each output | J2 buzzer, TP4 nothing |

The device has no clock battery. It gets the time when the portal opens, or from the internet on home WiFi. Without a valid time, quiet hours do not apply. Test alerts from the portal ignore quiet hours.

The buzzer must be an active type. A passive buzzer stays silent.

<img src="img/user_manual/alerts.png" width="320" alt="Figure 7. Alerts tab (simulated data).">

*Figure 7. Alerts tab (simulated data).*

### 6.8 Conexión: home WiFi

Home WiFi is only needed for updates and direct Slack. Use a 2.4 GHz network.

1. Open **Conexión** and tap **Configurar WiFi**.
2. Pick the network from the list, or type its name.
3. Enter the password and tap **Conectar**.
4. Check that the status shows **Conectado**. The device connects only if auto-update (on by default, in Sistema) or direct Slack is on.

Turn the **WiFi** switch off to save battery. The portal still works. Tap **Olvidar** to delete the saved network.

<img src="img/user_manual/network.png" width="320" alt="Figure 8. Connection tab (simulated data).">

*Figure 8. Connection tab (simulated data).*

### 6.9 Conexión: direct Slack (optional)

Configure home WiFi first. Create the Slack app once, from a computer with internet access (steps 1 to 4). The portal network has no internet, so then join it again for steps 5 to 7.

1. Go to **api.slack.com/apps** and select **Create New App > From a manifest**.
2. Choose your workspace and paste the manifest. The manifest is the app description in JSON: copy it from [slack.md](slack.md), or from **Añadir token** (**Copiar manifiesto**) in the portal before you leave its network.
3. Select **Install to Workspace**. Without this step no message arrives.
4. Under **Basic Information > App-Level Tokens**, create a token with the **connections:write** scope. Leave token rotation off.
5. In the portal, open **Conexión** and turn on **Slack directo**.
6. Paste the token, which starts with **xapp-**, and tap **Guardar token**.
7. Check that the status shows **Conectado**.

Direct Slack alerts on direct and group messages. It ignores your own messages, bots and edits. While it is connected, Slack notifications from the phone are ignored to avoid double alerts. Keeping WiFi on uses much more battery, so power the device by USB.

### 6.10 Sistema: updates, phones and device

- **Buscar / Instalar:** check for a new firmware version and install it. Needs home WiFi. Do not remove power during the update.
- **Actualizar automáticamente:** on by default. Installs only while USB power is connected.
- **Teléfonos > Olvidar:** deletes all paired phones. Also forget DeepPulse in each phone's Bluetooth settings.
- **Red del portal:** new password (8–64 characters) or open network. Tap Guardar. It applies the next time the portal opens.
- **Reiniciar / Cerrar portal:** restart the device or close the portal.

If a new firmware version fails to start, the device returns to the previous one.

<img src="img/user_manual/system.png" width="320" alt="Figure 9. System tab (simulated data).">

*Figure 9. System tab (simulated data).*

## 7. Mobile App (not verified)

The app configures the device over Bluetooth, without the portal. It has the same five tabs as the portal. It was written and builds in CI, but has not been tested against a board.

1. Open the app with Bluetooth on.
2. Tap your **DeepPulse** and accept pairing.
3. Change settings in the tabs, as described in section 6.

**Ver la app en modo demostración** opens the app without a device. On iPhone the app is only for configuration and must be built with Xcode on a Mac.

## 8. Internal Tools

### 8.1 Install or recover the firmware from the browser

1. Open **https://rodrigo6282.github.io/DeepPulse/** in Chrome or Edge on a computer.
2. Connect the board with a USB-C data cable.
3. Click **Instalar DeepPulse** and choose **USB JTAG/serial debug unit**.
4. Keep **erase device** unchecked to keep settings and paired phones. Check it for a factory reset.
5. Click **Install** and wait about 2 minutes.

Erasing the device removes all settings, WiFi, Slack token and paired phones; the portal password returns to deeppulse. If the board cannot connect, join test point TP6 (BOOT) to GND while plugging in the cable.

### 8.2 USB console

Connect USB-C to J3. Open any serial terminal on the board's port at 115200 baud (on Windows, find the COM number in Device Manager). With PlatformIO, set `monitor_port` in `firmware/platformio.ini` and run `pio device monitor` from the `firmware` folder. Type a command and press Enter.

| Command | Use |
|---|---|
| help | List commands |
| portal on \| off | Open or close the portal |
| ble | Show phone connection status |
| bleforget | Delete paired phones |
| rules | List notification rules |
| notify &lt;rule> | Simulate a notification |
| api get | Show all settings and status |
| api set ap_pass=NEWPASS | Reset the portal password |

## 9. Usage Best Practices

- Keep the device dry and away from dust and direct sunlight. It has no enclosure rating.
- Hold the board by its edges and avoid static discharge.
- Plug and unplug connectors by the plug, not the wires.
- Leave the antenna area of the module clear of metal.
- Turn home WiFi off on battery if you do not need updates or direct Slack.

## 10. Troubleshooting

| Problem | Solution |
|---|---|
| The portal network does not appear | Hold the button a full 3 seconds until the cyan flashes. Check power. |
| The page does not open | Browse to http://192.168.4.1. Turn off mobile data for a moment. |
| Page shows "Sin conexión con la placa" | Rejoin the DeepPulse WiFi network; the portal may have closed. |
| Forgot the portal password | Use the USB console (8.2). As a last resort, reinstall with erase (8.1), which deletes all settings and pairings. |
| DeepPulse is not in the Bluetooth list | Check Bluetooth. If 2 phones are connected, disconnect one. If paired before, forget it on the phone and in the portal. |
| iPhone connected but no alerts | Turn on Share System Notifications. Check the app's notifications, the rule in Apps and quiet hours. |
| Android connected but no alerts | Check notification access and Avisos de este teléfono. |
| Light but no sound | Check quiet hours, the Sonido switch and J2 setting. Use an active buzzer. |
| WiFi shows "No conecta" | Check the password. Use a 2.4 GHz network. |
| Slack shows "Token no válido" | Use an xapp- token with connections:write. |
| Slack connected but no alerts | Install the app to the workspace and check its user event subscriptions. |
| Update does not install by itself | Connect USB power. Check home WiFi and auto-update. |

### Support

Contact: pending. Report firmware issues at https://github.com/Rodrigo6282/DeepPulse/issues.
