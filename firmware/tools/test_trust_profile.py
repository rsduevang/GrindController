"""Parse the actual C++ profile output independently; only a public root is allowed."""
import plistlib
from pathlib import Path
import uuid

profile=plistlib.loads(Path('/tmp/grind-trust-profile.mobileconfig').read_bytes())
assert profile['PayloadType']=='Configuration' and profile['PayloadVersion']==1
assert set(profile)=={'PayloadType','PayloadVersion','PayloadIdentifier','PayloadUUID','PayloadDisplayName','PayloadDescription','PayloadContent'}
assert len(profile['PayloadContent'])==1
certificate=profile['PayloadContent'][0]
assert set(certificate)=={'PayloadType','PayloadVersion','PayloadIdentifier','PayloadUUID','PayloadDisplayName','PayloadCertificateFileName','PayloadContent'}
assert certificate['PayloadType']=='com.apple.security.root' and certificate['PayloadVersion']==1
assert certificate['PayloadContent']==bytes([1,2,3,4])
assert certificate['PayloadCertificateFileName'].endswith('.cer')
assert uuid.UUID(profile['PayloadUUID']).version==8
assert uuid.UUID(certificate['PayloadUUID']).version==8
assert profile['PayloadUUID']!=certificate['PayloadUUID']
print('Trust profile passed: valid plist, exact public root bytes, stable UUIDs, no other payloads')
