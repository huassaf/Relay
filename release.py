"""Build a signed package for the private Relay update channel."""
import argparse, struct, re
from pathlib import Path
from cryptography.hazmat.primitives import serialization as ser, hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils

def fields(public):
    raw=public.public_bytes(ser.Encoding.X962,ser.PublicFormat.UncompressedPoint)[1:]
    return ','.join('0x%02x' % b for b in raw)

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--key',required=True,type=Path)
    p.add_argument('--create-key',action='store_true')
    p.add_argument('--exe',type=Path,default=Path('build/Relay.exe'))
    p.add_argument('--out',type=Path,default=Path('updates/Relay.relayupdate'))
    args=p.parse_args()
    pub=Path(__file__).with_name('update_public.h')
    if args.create_key:
        if pub.exists() or args.key.exists():raise SystemExit('Do not replace a deployed signing key')
        k=ec.generate_private_key(ec.SECP256R1())
        with args.key.open('xb') as f:
            args.key.chmod(0o600)
            f.write(k.private_bytes(ser.Encoding.PEM,ser.PrivateFormat.PKCS8,ser.NoEncryption()))
        pub.write_text('#pragma once\ninline constexpr unsigned char updatePublic[64]={'+fields(k.public_key())+'};\n')
        return
    k=ser.load_pem_private_key(args.key.read_bytes(),None)
    if fields(k.public_key()) not in pub.read_text():raise SystemExit("Key does not match the app")
    v=Path(__file__).with_name('version.h').read_text()
    version=int(re.search(r'releaseNumber\s*=\s*(\d+)',v)[1])
    image=args.exe.read_bytes()
    if len(image)<65536 or len(image)>8388608 or image[:2]!=b'MZ':raise SystemExit('Invalid size or format')
    pe=struct.unpack_from('<I',image,60)[0]
    if image[pe:pe+6]!=b'PE\0\0\x64\x86':raise SystemExit('Expected a 64-bit Windows image')
    body=struct.pack('<8sII',b'RLYWIN01',version,len(image))+image
    signature=k.sign(body,ec.ECDSA(hashes.SHA256()))
    k.public_key().verify(signature,body,ec.ECDSA(hashes.SHA256()))
    r,s=utils.decode_dss_signature(signature)
    args.out.parent.mkdir(exist_ok=True)
    args.out.write_bytes(body+r.to_bytes(32,'big')+s.to_bytes(32,'big'))
    print('Packaged release',version,'at',args.out)
if __name__=='__main__':main()
