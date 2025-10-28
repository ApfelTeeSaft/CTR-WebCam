# Troubleshooting Guide

This guide covers common issues and solutions for the 3DS Webcam Bridge.

---

## Table of Contents

- [Connection Issues](#connection-issues)
- [Virtual Camera Issues](#virtual-camera-issues)
- [3DS Application Issues](#3ds-application-issues)
- [Performance Issues](#performance-issues)
- [Build Issues](#build-issues)
- [Platform-Specific Issues](#platform-specific-issues)

---

## Connection Issues

### 3DS Shows "CONNECTING..." But Never Connects

**Symptoms**: 3DS app shows "CONNECTING..." indefinitely, never reaches "STREAMING" status.

**Possible Causes**:

1. **Wrong IP Address**
   - **Check**: Verify the server IP on your 3DS matches your PC's IP
   - **Linux**: Run `ip addr show` or `hostname -I`
   - **Windows**: Run `ipconfig` in Command Prompt, look for IPv4 Address
   - **Solution**: Update the IP in the 3DS app or config file

2. **PC Server Not Running**
   - **Check**: Is `server.py` running on your PC?
   - **Solution**: Start the server first, then start streaming on 3DS

3. **Firewall Blocking Connection**
   - **Linux**:
     ```bash
     # Check firewall status
     sudo ufw status

     # Allow port 9000
     sudo ufw allow 9000/tcp
     ```
   - **Windows**:
     ```powershell
     # Run installer as Admin to add firewall rule automatically
     .\scripts\windows\pc-install.ps1 -Port 9000

     # Or manually add rule in Windows Defender Firewall
     ```

4. **Different Networks**
   - **Check**: Ensure 3DS and PC are on the same network
   - **Solution**: Connect both devices to the same Wi-Fi network

5. **Wrong Port**
   - **Check**: Server port matches (default: 9000)
   - **Solution**: Use same port on both sides, or specify with `--port` flag

**Verification Steps**:

```bash
# On PC (Linux/Mac)
nc -l 9000  # Listen on port 9000

# On PC (Windows PowerShell)
Test-NetConnection -ComputerName localhost -Port 9000

# Try connecting from 3DS
# If connection fails, it's a network/firewall issue
```

### Connection Drops Frequently

**Symptoms**: Stream starts but disconnects after a few seconds/minutes.

**Possible Causes**:

1. **Weak Wi-Fi Signal**
   - **Solution**: Move 3DS closer to Wi-Fi router
   - **Solution**: Reduce interference (microwave, cordless phones, etc.)

2. **Network Congestion**
   - **Solution**: Pause large downloads/uploads
   - **Solution**: Use QoS on router to prioritize 3DS

3. **PC Sleep/Screensaver**
   - **Solution**: Disable sleep mode while streaming
   - **Linux**: `sudo systemctl mask sleep.target suspend.target`
   - **Windows**: Settings → Power & Sleep → Never

4. **Timeout Issues**
   - **Solution**: Keep 3DS active (prevent sleep)
   - **Note**: Auto-reconnect should kick in after 3 seconds

### "Connection Refused" Error

**Symptoms**: Server logs show "Connection refused" or similar error.

**Causes**:
- Port already in use
- Server crashed

**Solutions**:

```bash
# Linux: Check what's using port 9000
sudo lsof -i :9000
sudo netstat -tulpn | grep 9000

# Kill the process if needed
sudo kill <PID>

# Windows: Check port usage
netstat -ano | findstr :9000

# Kill process by PID
taskkill /PID <PID> /F
```

---

## Virtual Camera Issues

### Windows: "No Virtual Camera Found"

**Symptoms**: Server fails to start or can't find OBS Virtual Camera.

**Solutions**:

1. **Install OBS Studio**
   ```powershell
   winget install -e --id OBSProject.OBSStudio
   ```

2. **Initialize Virtual Camera**
   - Open OBS Studio
   - Go to **Tools → VirtualCam → Start**
   - Wait for confirmation
   - Close OBS (virtual camera stays active)

3. **Verify Installation**
   - Open Camera app (Windows built-in)
   - Check if "OBS Virtual Camera" appears in device list

4. **Restart Required**
   - Sometimes requires system restart after OBS installation

5. **pyvirtualcam Not Installed**
   ```powershell
   .venv\Scripts\Activate.ps1
   pip install pyvirtualcam
   ```

### Linux: "/dev/video0: Device or Resource Busy"

**Symptoms**: Server fails to open `/dev/video0`, "device busy" error.

**Causes**: Another application is using the device.

**Solutions**:

1. **Find Processes Using Device**
   ```bash
   sudo fuser /dev/video0
   ```

2. **Close Applications**
   - Close browser tabs with camera access
   - Close Zoom, Discord, etc.
   - Close any other camera applications

3. **Force Kill Processes**
   ```bash
   sudo fuser -k /dev/video0
   ```

4. **Use Different Device**
   ```bash
   # List available video devices
   v4l2-ctl --list-devices

   # Use different device
   ./pc-server/run_server.sh --device /dev/video2
   ```

### Linux: "/dev/video0: No Such Device"

**Symptoms**: v4l2loopback device doesn't exist.

**Solutions**:

1. **Load v4l2loopback Module**
   ```bash
   ./scripts/create-v4l2.sh

   # Or manually
   sudo modprobe v4l2loopback devices=1 video_nr=0 card_label="3DS Webcam" exclusive_caps=1
   ```

2. **Verify Module Loaded**
   ```bash
   lsmod | grep v4l2loopback
   v4l2-ctl --list-devices
   ```

3. **Install v4l2loopback**
   ```bash
   sudo apt install v4l2loopback-dkms v4l2loopback-utils

   # Or run installer
   ./scripts/pc-install.sh
   ```

4. **Check Device Permissions**
   ```bash
   ls -l /dev/video*

   # Add user to video group if needed
   sudo usermod -a -G video $USER
   # Log out and back in for group to take effect
   ```

### Virtual Camera Not Showing in Applications

**Symptoms**: Applications (Zoom, Chrome, etc.) don't see the virtual camera.

**Solutions**:

1. **Verify Device Exists**
   - **Linux**: `ls /dev/video*`
   - **Windows**: Check Camera app

2. **Restart Application**
   - Some apps only detect cameras on launch
   - Close and reopen the application

3. **Check exclusive_caps**
   ```bash
   # Linux: Reload with exclusive_caps
   sudo modprobe -r v4l2loopback
   sudo modprobe v4l2loopback exclusive_caps=1
   ```

4. **Browser Permissions**
   - Grant camera permission in browser settings
   - Chrome: `chrome://settings/content/camera`
   - Firefox: `about:preferences#privacy` → Permissions → Camera

5. **Server Must Be Running**
   - Virtual camera only works when server is actively sending frames
   - Start server first, then open application

---

## 3DS Application Issues

### 3DS App Won't Launch / Crashes on Start

**Symptoms**: App doesn't start or crashes immediately.

**Solutions**:

1. **Check Homebrew Launcher**
   - Ensure Homebrew Launcher is up to date
   - Try other homebrew apps to verify it's working

2. **Verify File Placement**
   ```
   SD:/3ds/3ds-webcam-bridge/3ds-webcam-bridge.3dsx
   ```

3. **SD Card Issues**
   - Check SD card is properly inserted
   - Verify SD card is not corrupted
   - Try different SD card if available

4. **Insufficient Memory**
   - Close other homebrew apps before launching
   - Restart 3DS to clear memory

5. **Build Issues**
   - Rebuild the app: `./scripts/build-3ds.sh`
   - Ensure stb_image_write.h is properly downloaded

### Camera Initialization Failed

**Symptoms**: App starts but shows camera initialization error.

**Solutions**:

1. **Close Other Apps**
   - Some homebrew apps may hold camera resources
   - Restart 3DS and try again

2. **Try Different Camera**
   - Press SELECT to switch between Inner/Outer
   - One camera may work if the other doesn't

3. **Camera Hardware Issue**
   - Test camera with official Camera app
   - If official app fails, hardware issue likely

### 3D Mode Checkbox Disabled

**Symptoms**: Can't enable 3D checkbox.

**This is Normal**: The 3D checkbox is **intentionally disabled** when Inner camera is selected.

**Reason**: The inner (front-facing) camera has only one lens and cannot provide stereo 3D.

**Solution**:
1. Press **SELECT** to switch to Outer cameras
2. The 3D checkbox will become enabled
3. Press **X** to toggle 3D mode

### Black Screen / No Image

**Symptoms**: Stream connects but shows black screen on PC.

**Solutions**:

1. **Check Camera Lens**
   - Ensure lens cover is removed
   - Clean lens with soft cloth

2. **Lighting Conditions**
   - 3DS cameras need adequate lighting
   - Try in brighter environment

3. **Auto-Exposure Issues**
   - Point camera at evenly-lit scene
   - Avoid pointing directly at lights

---

## Performance Issues

### Low Frame Rate (< 10 FPS)

**Symptoms**: Choppy/laggy stream, low FPS reported.

**Solutions**:

1. **Reduce Resolution** (requires rebuilding)
   - Edit `3ds-app/source/camera_stream.h`
   - Change `CAM_WIDTH` to 320 and rebuild
   - Lower resolution = faster capture/encode

2. **Lower JPEG Quality**
   - Edit `3ds-app/source/camera_stream.h`
   - Change `JPEG_QUALITY` from 65 to 50
   - Lower quality = faster encoding, less bandwidth

3. **Network Optimization**
   - Move 3DS closer to Wi-Fi router
   - Use 5 GHz Wi-Fi for PC (3DS stays on 2.4 GHz)
   - Reduce network congestion

4. **Use Mono Mode**
   - Disable 3D mode on 3DS
   - Stereo mode requires 2× bandwidth and processing

5. **PC Performance**
   ```bash
   # Check CPU usage
   top  # Linux
   Task Manager  # Windows

   # Close unnecessary applications
   ```

### High Latency / Delay

**Symptoms**: Noticeable delay between 3DS movement and PC display.

**Expected Latency**: 100-200ms is normal due to:
- Camera capture: ~30ms
- JPEG encoding: ~40ms
- Network transmission: ~20-50ms
- JPEG decoding: ~10ms
- Display pipeline: ~20-40ms

**To Reduce**:
1. Use wired Ethernet for PC
2. Minimize Wi-Fi interference
3. Lower JPEG quality (trades quality for speed)
4. Use mono mode instead of stereo

### Stuttering / Frame Drops

**Symptoms**: Uneven frame delivery, periodic freezes.

**Solutions**:

1. **Network Issues**
   - Check Wi-Fi signal strength
   - Move 3DS closer to router
   - Change Wi-Fi channel to less congested one

2. **CPU Throttling**
   - 3DS may throttle when hot
   - Let 3DS cool down
   - Use in cooler environment

3. **Bandwidth Saturation**
   - Pause downloads/uploads
   - Close streaming services
   - Monitor network with `iftop` (Linux) or Task Manager (Windows)

---

## Build Issues

### "DEVKITARM is not set"

**Symptoms**: Build fails with environment variable error.

**Solution**:

```bash
# Set environment variables
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$PATH

# Add to ~/.bashrc for persistence
echo 'export DEVKITPRO=/opt/devkitpro' >> ~/.bashrc
echo 'export DEVKITARM=$DEVKITPRO/devkitARM' >> ~/.bashrc
echo 'export PATH=$DEVKITARM/bin:$PATH' >> ~/.bashrc
source ~/.bashrc
```

### "stb_image_write.h: No Such File"

**Symptoms**: Compilation fails, can't find stb_image_write.h.

**Solution**:

```bash
# Download stb_image_write.h
wget https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h \
     -O 3ds-app/source/third_party/stb_image_write.h

# Or run build script (downloads automatically)
./scripts/build-3ds.sh
```

### "libctru Not Found"

**Symptoms**: Linker errors, missing libctru symbols.

**Solution**:

```bash
# Install libctru
sudo dkp-pacman -S libctru

# Or run full installer
./scripts/install-devkitpro.sh
```

### Build Succeeds But .3dsx Not Created

**Symptoms**: Make completes but no output file.

**Check**:

```bash
# Look in dist directory
ls -la dist/

# Check for errors in make output
./scripts/build-3ds.sh 2>&1 | tee build.log
grep -i error build.log
```

**Solution**:
- Ensure `dist/` directory exists: `mkdir -p dist`
- Check Makefile paths
- Verify devkitARM installation

---

## Platform-Specific Issues

### Windows: "winget: command not found"

**Symptoms**: Installer script fails, winget not available.

**Solution**:

1. **Install App Installer** from Microsoft Store
2. **Or download manually**: https://github.com/microsoft/winget-cli/releases
3. **Update Windows**: winget requires Windows 10 1809 or later

### Windows: PowerShell Execution Policy Error

**Symptoms**: Scripts won't run, "execution policy" error.

**Solution**:

```powershell
# Temporary (current session only)
Set-ExecutionPolicy Bypass -Scope Process -Force

# Or run scripts with bypass flag
powershell -ExecutionPolicy Bypass -File .\scripts\windows\pc-install.ps1
```

### Linux: Permission Denied on Scripts

**Symptoms**: Can't execute `.sh` scripts.

**Solution**:

```bash
# Make scripts executable
chmod +x scripts/*.sh
chmod +x pc-server/run_server.sh

# Or run with bash
bash scripts/build-3ds.sh
```

### Linux: "apt-get: command not found"

**Symptoms**: Installer fails on non-Debian systems.

**Solution** (for other distros):

**Fedora/RHEL**:
```bash
sudo dnf install v4l2loopback akmod-v4l2loopback ffmpeg python3 python3-pip
```

**Arch**:
```bash
sudo pacman -S v4l2loopback-dkms ffmpeg python python-pip
```

Then manually create venv and install Python packages:
```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r pc-server/requirements.txt
```

---

## Diagnostic Commands

### Check System Status

**Linux**:
```bash
# Check v4l2loopback
lsmod | grep v4l2loopback
v4l2-ctl --list-devices

# Check network
ip addr show
ss -tulpn | grep 9000

# Test virtual camera
ffplay /dev/video0  # Requires ffmpeg

# Check Python environment
source .venv/bin/activate
python --version
pip list | grep -E "pyvirtualcam|pillow|numpy"
```

**Windows**:
```powershell
# Check OBS installation
Test-Path "C:\Program Files\obs-studio\bin\64bit\obs64.exe"

# Check Python
python --version
pip list | findstr /I "pyvirtualcam pillow numpy"

# Check network
ipconfig
netstat -ano | findstr :9000

# Test virtual camera
# Open Camera app and check device list
```

### Enable Verbose Logging

```bash
# Linux
./pc-server/run_server.sh --verbose

# Windows
.\pc-server\run_server.ps1 -Verbose
```

This will show detailed frame information:
- Frame type (mono/stereo)
- JPEG sizes
- Dimensions
- Processing time

---

## Getting Help

### Before Asking for Help

1. **Check this guide** for your specific issue
2. **Review logs** with `--verbose` flag
3. **Verify requirements** (network, versions, etc.)
4. **Try basic troubleshooting** (restart, reconnect, etc.)

### When Reporting Issues

Include:

1. **Platform Information**
   - OS (Ubuntu 22.04, Windows 11, etc.)
   - Python version: `python --version`
   - 3DS model (Old 3DS, New 3DS XL, etc.)

2. **Error Messages**
   - Full error output
   - Verbose logs if available

3. **Steps to Reproduce**
   - What were you doing when it failed?
   - Can you reproduce it consistently?

4. **Configuration**
   - Command line arguments used
   - Config file contents (if any)
   - Network topology (router, switches, etc.)

5. **What You've Tried**
   - Troubleshooting steps already attempted
   - Results of those attempts

### Community Resources

- **GitHub Issues**: https://github.com/your-username/3ds-webcam-bridge/issues
- **3DS Homebrew Community**: https://www.3dbrew.org/
- **devkitPro Forums**: https://devkitpro.org/viewforum.php

---

## Known Issues & Workarounds

### Issue: Stereo Frames Slightly Desynchronized

**Impact**: Left and right frames may be 1-2 frames apart.

**Workaround**: None currently. This is due to sequential capture. Impact is minimal (<50ms difference).

**Future Fix**: Hardware-synchronized capture (if possible via libctru extensions).

### Issue: Windows Dual Mode Requires Manual OBS Config

**Impact**: Can't easily create multiple virtual cameras on Windows.

**Workaround**:
1. Use OBS plugins to create multiple virtual cameras
2. Or use side-by-side mode instead

**Future Fix**: Investigate alternative virtual camera drivers for Windows.

### Issue: 3DS Sleep Mode Disconnects

**Impact**: 3DS entering sleep mode kills the stream.

**Workaround**: Keep 3DS active, disable auto-sleep in system settings.

**Future Fix**: Detect sleep and reconnect automatically.

---

## Advanced Troubleshooting

### Network Packet Capture

**Linux**:
```bash
# Capture traffic on port 9000
sudo tcpdump -i any -w capture.pcap port 9000

# Analyze with Wireshark
wireshark capture.pcap
```

**Windows**:
```powershell
# Use Wireshark directly
# Filter: tcp.port == 9000
```

### Debugging Python Server

```bash
# Run with Python debugger
python -m pdb pc-server/server.py --verbose

# Or add breakpoints in code
import pdb; pdb.set_trace()
```

### Testing Without 3DS

Create a test client to verify server:

```python
import socket
import struct

sock = socket.socket()
sock.connect(('localhost', 9000))

# Send mono frame header
header = b'\x00\x01' + struct.pack('>I', 1024)  # 1KB test frame
sock.send(header)
sock.send(b'\xff\xd8' + b'\x00' * 1022 + b'\xff\xd9')  # Fake JPEG

sock.close()
```

---

**Last Updated**: 2025-10-28
