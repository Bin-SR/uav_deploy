"""Listen for valid MAVLink autopilot heartbeats without transmitting."""
import os
import subprocess
import serial
import struct
import time

PORT = "/dev/serial/by-id/usb-MicoAir_MicoAir743v2_0-if00"


def crc(data):
    value = 0xffff
    for byte in data:
        tmp = byte ^ (value & 255)
        tmp ^= (tmp << 4) & 255
        value = (value >> 8) ^ (tmp << 8) ^ (tmp << 3) ^ (tmp >> 4)
    return value


def heartbeats(data):
    for i, magic in enumerate(data):
        if magic not in (253, 254):
            continue
        header = 10 if magic == 253 else 6
        end = i + header + 9
        if end + 2 > len(data) or data[i+1] != 9:
            continue
        if magic == 253:
            system, component = data[i+5:i+7]
            msg = data[i+7:i+10]
        else:
            system, component = data[i+3:i+5]
            msg = data[i+5:i+6]
        if any(msg) or crc(data[i+1:end] + bytes([50])) != int.from_bytes(data[end:end+2], 'little'):
            continue
        _, vehicle, autopilot, mode, status, version = struct.unpack('<IBBBBB',data[end-9:end])
        if autopilot != 8 and version == 3:
            yield system, component, vehicle, autopilot, bool(mode & 128), status


def main():
    port = os.path.realpath(PORT)
    if not os.path.exists(port):
        raise SystemExit("未找到 MicoAir743v2，请检查 USB 连接")
    if subprocess.run(['fuser', '-v', port]).returncode == 0:
        raise SystemExit("串口正在使用，请先断开 MicoConfigurator 或其他串口程序")
    data = bytearray()
    try:
        with serial.Serial(port, 115200, timeout=0.25, exclusive=True) as link:
            stop = time.monotonic() + 10
            while time.monotonic() < stop:
                data.extend(link.read(16384))
    except (serial.SerialException, OSError) as error:
        raise SystemExit(str(error))
    beats = list(heartbeats(data))
    print(f'{len(data)} bytes, {len(beats)} valid autopilot heartbeats')
    if not beats:
        raise SystemExit('No verified MAVLink heartbeat')
    system, component, vehicle, ap, armed, status = beats[-1]
    firmware = {3:'ArduPilot',12:'PX4'}.get(ap,ap)
    print(f'{firmware} sys={system} comp={component} vehicle={vehicle} armed={armed} status={status}')


if __name__ == '__main__':
    main()
