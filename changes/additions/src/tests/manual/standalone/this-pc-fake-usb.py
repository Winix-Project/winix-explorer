from pathlib import Path
import sys
import xml.etree.ElementTree as ET

probe = Path(sys.argv[1])
mount = probe / "fixture" / "USB"
mount.mkdir(parents=True)
source = ET.parse("src/tests/data/fakecomputer.xml")
machine = ET.Element("machine")
for suffix in ("/computer", "/storage_serial_XOY4_5206", "/volume_part1_size_993284096"):
    node = next(node for node in source.getroot().findall("device") if node.attrib["udi"].endswith(suffix))
    machine.append(node)
    props = {prop.attrib["key"]: prop for prop in node.findall("property")}
    if suffix.endswith("5206"):
        props["parent"].text = "/org/kde/solid/fakehw/computer"
        props["interfaces"].text = "StorageDrive,Block"
    if suffix.endswith("993284096"):
        props["name"].text = "This PC Test USB"
        props["isMounted"].text = "false"
        props["mountPoint"].text = str(mount)
        ET.SubElement(node, "property", {"key": "label"}).text = "This PC Test USB"
ET.ElementTree(machine).write(probe / "solid.xml", encoding="utf-8", xml_declaration=True)
