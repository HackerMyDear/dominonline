"""Fail-closed offline contract for an actual UAT WindowsServer archive.

Does not certify startup, packet encryption, hosting, or backend admission.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import base64


def contains_private_credential(text: str) -> bool:
    if re.search(r'-----BEGIN (?:[A-Z0-9]+ )?PRIVATE KEY-----', text):
        return True
    fields = r'(?:service_role|database_password|allocator_credential|encryption_key|server_proof)'
    values = re.compile(r'(?:sb_secret_[A-Za-z0-9_-]+|' + fields + r'[\"\']?\s*[=:]\s*[\"\']?[A-Za-z0-9_+/-]{16,})', re.I)
    if values.search(text):
        return True
    # Legacy service-role API keys are JWTs and can appear under generic key names.
    for token in re.findall(r'eyJ[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+', text):
        try:
            payload = token.split('.')[1]
            claims = json.loads(base64.urlsafe_b64decode(payload + '=' * (-len(payload) % 4)))
            if claims.get('role') == 'service_role':
                return True
        except (ValueError, UnicodeDecodeError, AttributeError):
            continue
    return False


def digest(file: Path) -> str:
    result = hashlib.sha256()
    with file.open('rb') as stream:
        while chunk := stream.read(8 * 1024 * 1024):
            result.update(chunk)
    return result.hexdigest()


def verify(directory: Path, engine_root: Path) -> dict:
    directory = directory.resolve(strict=True)
    version = json.loads((engine_root / 'Engine/Build/Build.version').read_text())
    if [version.get(k) for k in ('MajorVersion', 'MinorVersion', 'PatchVersion')] != [5, 8, 3]:
        raise ValueError('Engine must be UE 5.8.3')
    if (engine_root / 'Engine/Build/InstalledBuild.txt').exists():
        raise ValueError('Engine provenance must be the matching source checkout')
    entries = list(directory.rglob('*'))
    if any(p.is_symlink() or p.is_junction() for p in entries):
        raise ValueError('Linked files/directories found in artifact')
    files = [p for p in entries if p.is_file() and p.name != 'server-artifact-manifest.json']
    servers = [p for p in files if p.name == 'DominonlineServer.exe' and p.parent.name == 'Win64']
    if len(servers) != 1:
        raise ValueError('Exactly one runtime Binaries/Win64/DominonlineServer.exe is required')
    with servers[0].open('rb') as stream:
        header = stream.read(64)
        if header[:2] != b'MZ' or len(header) != 64 or servers[0].stat().st_size < 128:
            raise ValueError('Server executable is not a PE image')
        stream.seek(struct.unpack_from('<I', header, 60)[0])
        signature = stream.read(6)
        if signature[:4] != b'PE\0\0' or len(signature) != 6 or struct.unpack_from('<H', signature, 4)[0] != 0x8664:
            raise ValueError('Server executable must be native x64 PE')
    receipts = [p for p in files if p.name == 'DominonlineServer.target']
    if len(receipts) != 1:
        raise ValueError('Server build receipt is required for provenance')
    receipt = json.loads(receipts[0].read_text(encoding='utf-8-sig'))
    if receipt.get('TargetName') != 'DominonlineServer' or receipt.get('TargetType') != 'Server' or receipt.get('Configuration') != 'Development' or receipt.get('Platform') != 'Win64':
        raise ValueError('Build receipt must identify Development Server Win64')
    if [receipt.get('Version', {}).get(k) for k in ('MajorVersion', 'MinorVersion', 'PatchVersion')] != [5, 8, 3]:
        raise ValueError('Server receipt must identify UE 5.8.3')
    if not any(p.suffix.lower() == '.pak' and p.stat().st_size > 0 for p in files):
        raise ValueError('Cooked PAK content is required')
    if not any(p.suffix.lower() == '.dll' for p in files):
        raise ValueError('Staged runtime DLL dependencies are required')
    for file in files:
        relative = file.relative_to(directory)
        if file.is_symlink() or any(part.lower() in {'source', '.git', '.codex', 'accounts', 'supabase'} for part in relative.parts):
            raise ValueError('Developer files or linked files found in artifact')
        if file.name.startswith('.env') or file.suffix.lower() in {'.dpapi', '.key', '.sql', '.py', '.ps1'}:
            raise ValueError('Private/developer material found in artifact')
        if file.suffix.lower() in {'.ini', '.json', '.txt', '.xml', '.uproject', '.pem'}:
            text = file.read_text(errors='ignore')
            # Unreal's HTTPS runtime may stage its public CA certificate bundle.
            if file.suffix.lower() == '.pem' and '-----BEGIN CERTIFICATE-----' not in text:
                raise ValueError('Only public certificates may be staged as PEM')
            if contains_private_credential(text):
                raise ValueError('Possible private credential found in artifact; details suppressed')
    manifest = {
        'artifact': str(directory), 'bytes': sum(p.stat().st_size for p in files),
        'server': str(servers[0].relative_to(directory)), 'engine': version,
        'project_build': 'dominonline-2', 'protocol': 2, 'map': '/Game/Maps/CafeGameplay_V2',
        'encryption': 'aes-256-gcm', 'runtime_proof': 'environment:DOMINONLINE_MATCH_SERVER_PROOF',
        'ports': {'game_udp': 7777, 'backend_outbound_tcp': 443},
        'startup_validated': False, 'encrypted_native_flow_validated': False,
        'files': [{'path': str(p.relative_to(directory)), 'bytes': p.stat().st_size,
                   'sha256': digest(p)} for p in files],
    }
    (directory / 'server-artifact-manifest.json').write_text(json.dumps(manifest, indent=2))
    return {k: manifest[k] for k in ('artifact', 'bytes', 'server', 'startup_validated')}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('directory', type=Path)
    parser.add_argument('--engine-root', required=True, type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(verify(args.directory, args.engine_root)))
    except (OSError, ValueError, struct.error):
        print('Artifact verification failed; actual cooked source-built server archive required.')
        raise SystemExit(1)
