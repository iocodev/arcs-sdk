#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""
Update device path in device_map.yaml file
Usage: ./update_device_map.py <device_path> [config_file_path]
"""

import sys
import os
import re
import shutil


def _split_device_ports(device_ports_arg):
    if device_ports_arg is None:
        return []

    parts = re.split(r'[\s,]+', str(device_ports_arg).strip())
    return [p for p in parts if p]


def _validate_device_port(device_port):
    if not re.match(r'^/dev/(tty[A-Za-z0-9]+)$', device_port):
        sys.stderr.write("ERROR: Invalid device path format '{}'\n".format(device_port))
        sys.stderr.write("Device path should be like /dev/ttyACM0 or /dev/ttyUSB0\n")
        return False
    return True

def update_device_map(device_port, config_file=None):
    """Update device path in config file"""
    device_ports = _split_device_ports(device_port)
    if not device_ports:
        sys.stderr.write("ERROR: No device ports provided\n")
        return False

    for p in device_ports:
        if not _validate_device_port(p):
            return False

    # Determine config file path
    if not config_file:
        config_file = "../device_map/device_map.yaml"

    # Build full path
    if os.path.isabs(config_file):
        full_path = config_file
    elif config_file.startswith('.'):
        # Path relative to project root
        script_dir = os.path.dirname(os.path.abspath(__file__))
        project_root = os.path.abspath(os.path.join(script_dir, "../.."))
        full_path = os.path.join(project_root, config_file)
    else:
        # Path relative to script directory
        script_dir = os.path.dirname(os.path.abspath(__file__))
        full_path = os.path.join(script_dir, config_file)

    # Check if config file exists
    if not os.path.isfile(full_path):
        sys.stderr.write("ERROR: Configuration file not found: {}\n".format(full_path))
        return False

    # Backup original file
    backup_path = full_path + ".bak"
    shutil.copyfile(full_path, backup_path)

    try:
        # Read file content with error handling
        try:
            with open(full_path, 'r', encoding='utf-8') as f:
                content = f.read()
        except UnicodeDecodeError:
            # Fall back to system default encoding if utf-8 fails
            with open(full_path, 'r') as f:
                content = f.read()

        device_re = re.compile(r'^(\s+device:\s+)(/dev/tty[A-Za-z0-9]+|.*?)(\s+#.*?)?$', flags=re.MULTILINE)
        serial_re = re.compile(r'^(\s+serial_port:\s+)(/dev/tty[A-Za-z0-9]+|.*?)(\s+#.*?)?$', flags=re.MULTILINE)

        device_matches = device_re.findall(content)
        serial_matches = serial_re.findall(content)

        strict = os.environ.get('UPDATE_DEVICE_MAP_STRICT', '').strip().lower() in ('1', 'true', 'yes', 'on')

        if (len(device_matches) < len(device_ports) or len(serial_matches) < len(device_ports)):
            if (not strict) and len(device_matches) == 1 and len(serial_matches) == 1 and len(device_ports) > 1:
                sys.stderr.write(
                    "WARN: Multiple device ports provided ({}), but device_map only has 1 entry. "
                    "Using the first port: {}\n".format(
                        ",".join(device_ports), device_ports[0]
                    )
                )
                device_ports = device_ports[:1]
            else:
                sys.stderr.write(
                    "ERROR: device_map entries not enough. device:{} serial_port:{} need:{}\n".format(
                        len(device_matches), len(serial_matches), len(device_ports)
                    )
                )
                sys.stderr.write("Tip: set UPDATE_DEVICE_MAP_STRICT=0 to auto-pick the first port when only one entry exists\n")
                return False

        def _replace_in_order(src, compiled_re, values):
            matches = list(compiled_re.finditer(src))
            if len(matches) < len(values):
                return None

            spans = []
            for i, m in enumerate(matches[:len(values)]):
                prefix_end = m.start(2)
                value_end = m.end(2)
                spans.append((prefix_end, value_end, values[i]))

            out = src
            for start, end, v in reversed(spans):
                out = out[:start] + v + out[end:]
            return out

        content2 = _replace_in_order(content, device_re, device_ports)
        if content2 is None:
            sys.stderr.write("ERROR: device_map entries not enough. device:{} need:{}\n".format(len(device_matches), len(device_ports)))
            return False
        content = content2

        content2 = _replace_in_order(content, serial_re, device_ports)
        if content2 is None:
            sys.stderr.write("ERROR: device_map entries not enough. serial_port:{} need:{}\n".format(len(serial_matches), len(device_ports)))
            return False
        content = content2

        # Write back to file with error handling
        try:
            with open(full_path, 'w', encoding='utf-8') as f:
                f.write(content)
        except UnicodeEncodeError:
            # Fall back to system default encoding if utf-8 fails
            with open(full_path, 'w') as f:
                f.write(content)

        if len(device_ports) == 1:
            print("Successfully updated device path to {}".format(device_ports[0]))
        else:
            print("Successfully updated device paths to {}".format(",".join(device_ports)))
        print("Config file: {}".format(full_path))
        print("Original file backed up to {}".format(backup_path))
        return True
        
    except Exception as e:
        sys.stderr.write("ERROR: Failed to update configuration file: {}\n".format(e))
        # Restore from backup if error occurs
        if os.path.exists(backup_path):
            shutil.copyfile(backup_path, full_path)
            sys.stderr.write("Restored configuration file from backup\n")
        return False

def main():
    # Check arguments
    if len(sys.argv) < 2:
        print("Usage: {} <device_path> [config_file_path]".format(sys.argv[0]))
        print("Example: {} /dev/ttyACM0 ../device_map/device_map.yaml".format(sys.argv[0]))
        sys.exit(1)

    # Device path
    device_port = sys.argv[1]
    
    # Optional config file path
    config_file = sys.argv[2] if len(sys.argv) > 2 else None
    
    # Update config file
    success = update_device_map(device_port, config_file)
    sys.exit(0 if success else 1)

if __name__ == "__main__":
    main()
