"""Verify the signed channel, then export the app for a first installation."""
from pathlib import Path
import argparse
import hashlib
import re
import struct
import zipfile
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils

def verified_image(root):
    package = (root / "updates/Relay.relayupdate").read_bytes()
    magic, ver, n = struct.unpack_from("<8sII", package)
    wanted = int(re.search(r"releaseNumber\s*=\s*(\d+)", (root / "version.h").read_text())[1])
    if magic != b"RLYWIN01" or ver != wanted or n != len(package)-80 or not 65536 <= n <= 8388608:
        raise ValueError("Check the version, header and package length")
    public = bytes.fromhex("".join(re.findall(r"0x([0-9a-fA-F]{2})", (root / "update_public.h").read_text())))
    key = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), b"\x04" + public)
    r, s = (int.from_bytes(part,"big") for part in (package[-64:-32],package[-32:]))
    key.verify(utils.encode_dss_signature(r,s), package[:-64], ec.ECDSA(hashes.SHA256()))
    image = package[16:-64]
    pe = struct.unpack_from("<I",image,60)[0]
    if image[:2] != b"MZ" or image[pe:pe+6] != b"PE\0\0\x64\x86":
        raise ValueError("Expected x64 Windows executable")
    return image, f"{ver//1000000}.{ver//1000%1000}.{ver%1000}"

def archive(path,files):
    path.parent.mkdir(exist_ok=True, parents=True)
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name,data in files.items():
            z.writestr(name,data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() or z.namelist()!=list(files) or any(z.read(k)!=v for k,v in files.items()):
            raise ValueError("Archive check failed")
    print(path, path.stat().st_size, "bytes")

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--distribution",type=Path,help="Also export a versioned ZIP with the quick-start guide into this folder")
    args = p.parse_args()
    root = Path(__file__).resolve().parent
    image,version = verified_image(root)
    digest = hashlib.sha256(image).hexdigest()
    print("Relay.exe",version,"SHA-256",digest)
    guide = (root / "Start-Here.txt").read_bytes()
    if digest.encode() not in guide or not guide.startswith(("RELAY " + version + " ").encode()):
        raise ValueError("Update the version and SHA-256 in Start-Here.txt before packaging")
    archive(root / "downloads/Relay-Windows-x64.zip", {"Relay.exe":image})
    if args.distribution:
        archive(args.distribution / f"Relay-{version}-Windows-x64.zip", {"Relay.exe":image,"Start-Here.txt":guide})

if __name__ == "__main__":
    main()
