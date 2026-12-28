"""Issue a constrained local HTTPS certificate without moving the device key.

Private CA material stays under LOCALAPPDATA, never in the repository. The
device's existing certificate supplies its public key. Clients trust the CA
once; the same CA can issue replacement leaves before expiry or after IP changes.
"""
import argparse
from datetime import datetime, timedelta, timezone
import hashlib
import ipaddress
import json
import os
import plistlib
import uuid
from pathlib import Path
import socket
import ssl
import time

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID
import urllib3


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ip',default='192.168.0.148')
    parser.add_argument('--prepare-only',action='store_true')
    args = parser.parse_args()
    address = ipaddress.ip_address(args.ip)
    if not address in ipaddress.ip_network('192.168.0.0/16'):
        parser.error('This installation CA is constrained to its private 192.168/16 LAN')
    private = Path(os.environ['LOCALAPPDATA'])/'GrindController'
    identity_dir = private/'browser-test'
    ca_dir = private/'browser-ca'
    ca_dir.mkdir(parents=True,exist_ok=True)
    owner = json.loads((identity_dir/'owner.json').read_text(encoding='utf-8'))
    previous = x509.load_pem_x509_certificate(owner['certificate'].encode())
    now = datetime.now(timezone.utc)
    ca_file,key_file = ca_dir/'ca.pem',ca_dir/'ca-key.pem'
    if ca_file.exists() != key_file.exists():
        raise RuntimeError('Incomplete CA identity: restore both original files')
    if ca_file.exists():
        ca = x509.load_pem_x509_certificate(ca_file.read_bytes())
        ca_key = serialization.load_pem_private_key(key_file.read_bytes(),password=None)
        assert ca.public_key().public_bytes(serialization.Encoding.DER,serialization.PublicFormat.SubjectPublicKeyInfo)==ca_key.public_key().public_bytes(serialization.Encoding.DER,serialization.PublicFormat.SubjectPublicKeyInfo)
    else:
        ca_key = ec.generate_private_key(ec.SECP256R1())
        subject = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'GrindController Local CA')])
        ca = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
            .public_key(ca_key.public_key()).serial_number(x509.random_serial_number())
            .not_valid_before(now-timedelta(days=1)).not_valid_after(now+timedelta(days=3650))
            .add_extension(x509.BasicConstraints(ca=True,path_length=0),critical=True)
            .add_extension(x509.KeyUsage(digital_signature=False,content_commitment=False,key_encipherment=False,data_encipherment=False,key_agreement=False,key_cert_sign=True,crl_sign=True,encipher_only=None,decipher_only=None),critical=True)
            .add_extension(x509.NameConstraints(permitted_subtrees=[x509.DNSName('gc-s3.local'),x509.IPAddress(ipaddress.ip_network('192.168.0.0/16'))],excluded_subtrees=None),critical=True)
            .add_extension(x509.SubjectKeyIdentifier.from_public_key(ca_key.public_key()),critical=False)
            .sign(ca_key,hashes.SHA256()))
        key_file.write_bytes(ca_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
        ca_file.write_bytes(ca.public_bytes(serialization.Encoding.PEM))
    assert ca.extensions.get_extension_for_class(x509.BasicConstraints).value.path_length==0
    constraints = ca.extensions.get_extension_for_class(x509.NameConstraints).value.permitted_subtrees
    assert x509.DNSName('gc-s3.local') in constraints and x509.IPAddress(ipaddress.ip_network('192.168.0.0/16')) in constraints
    leaf = (x509.CertificateBuilder().subject_name(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'gc-s3.local')]))
        .issuer_name(ca.subject).public_key(previous.public_key()).serial_number(x509.random_serial_number())
        .not_valid_before(now-timedelta(days=1)).not_valid_after(now+timedelta(days=365))
        .add_extension(x509.BasicConstraints(ca=False,path_length=None),critical=True)
        .add_extension(x509.KeyUsage(digital_signature=True,content_commitment=False,key_encipherment=False,data_encipherment=False,key_agreement=False,key_cert_sign=False,crl_sign=False,encipher_only=None,decipher_only=None),critical=True)
        .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]),critical=False)
        .add_extension(x509.SubjectAlternativeName([x509.DNSName('gc-s3.local'),x509.IPAddress(address),x509.IPAddress(ipaddress.ip_address('192.168.4.1'))]),critical=False)
        .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(ca_key.public_key()),critical=False)
        .sign(ca_key,hashes.SHA256()))
    leaf.verify_directly_issued_by(ca)
    leaf_pem = leaf.public_bytes(serialization.Encoding.PEM)
    (ca_dir/'device.pem').write_bytes(leaf_pem)
    public = Path(__file__).resolve().parents[1]/'artifacts'/'GrindController-Local-CA.cer'
    public.parent.mkdir(parents=True,exist_ok=True)
    ca_der = ca.public_bytes(serialization.Encoding.DER)
    public.write_bytes(ca_der)
    (ca_dir/'ca.cer').write_bytes(ca_der)
    profile_file = public.with_name('GrindController-Local-HTTPS.mobileconfig')
    existing_profile = plistlib.loads(profile_file.read_bytes()) if profile_file.exists() else None
    if not existing_profile or existing_profile['PayloadContent'][0]['PayloadContent'] != ca_der:
        identifier = hashlib.sha256(ca_der).hexdigest()
        profile = {
            'PayloadType':'Configuration', 'PayloadVersion':1,
            'PayloadIdentifier':'local.grindcontroller.https.trust',
            'PayloadUUID':str(uuid.uuid5(uuid.NAMESPACE_URL,'grindcontroller-profile:'+identifier)),
            'PayloadDisplayName':'GrindController Local HTTPS',
            'PayloadDescription':'Trust the owner-controlled local CA for gc-s3.local and private controller IPs. Contains only the public CA certificate.',
            'PayloadContent':[{
                'PayloadType':'com.apple.security.root', 'PayloadVersion':1,
                'PayloadIdentifier':'local.grindcontroller.https.ca',
                'PayloadUUID':str(uuid.uuid5(uuid.NAMESPACE_URL,'grindcontroller-root:'+identifier)),
                'PayloadDisplayName':'GrindController Local CA',
                'PayloadCertificateFileName':'GrindController-Local-CA.cer',
                'PayloadContent':ca_der,
            }],
        }
        profile_file.write_bytes(plistlib.dumps(profile))
    print('Local CA public certificate:',public)
    print('iPhone/iPad public trust profile:',profile_file)
    print('CA SHA256:',hashlib.sha256(ca_der).hexdigest())
    print('Server names: gc-s3.local,',args.ip,', 192.168.4.1; validity: one year')
    if args.prepare_only:
        return

    local = previous.issuer == ca.subject
    trust = ca_file if local else identity_dir/'device.pem'
    hostname = 'gc-s3.local' if local else 'GrindControllerS3'
    connection = urllib3.HTTPSConnectionPool(args.ip,port=443,cert_reqs='CERT_REQUIRED',ca_certs=str(trust),assert_hostname=hostname,timeout=30,retries=False)
    headers = urllib3.make_headers(basic_auth='owner:'+owner['owner_password'])
    headers.update({'Content-Type':'application/json','X-Grind-Request':'1'})
    body = json.dumps({'certificate':leaf_pem.decode(),'ca':ca_file.read_text(encoding='ascii')}).encode()
    response = connection.request('POST','/api/certificate',body=body,headers=headers)
    if response.status != 200:
        raise RuntimeError('Certificate not installed; HTTP '+str(response.status))
    connection.close()
    expected = leaf.public_bytes(serialization.Encoding.DER)
    context = ssl.create_default_context(cafile=str(ca_file))
    for attempt in range(60):
        try:
            with socket.create_connection((args.ip,443),timeout=4) as raw:
                with context.wrap_socket(raw,server_hostname='gc-s3.local') as secured:
                    if secured.getpeercert(binary_form=True)==expected:
                        break
        except (OSError,ssl.SSLError):
            pass
        time.sleep(1)
    else:
        raise RuntimeError('Certificate saved but new HTTPS identity not observed; private backups retained')
    if not local:
        (identity_dir/'device-before-local-ca.pem').write_text(owner['certificate'],encoding='ascii')
    owner['certificate'] = leaf_pem.decode()
    (identity_dir/'owner.json').write_text(json.dumps(owner),encoding='utf-8')
    (identity_dir/'device.pem').write_bytes(leaf_pem)
    (identity_dir/'trust.pem').write_bytes(ca_file.read_bytes())
    print('Installed and verified local HTTPS; device private key and all login passwords retained')


if __name__=='__main__':
    main()
