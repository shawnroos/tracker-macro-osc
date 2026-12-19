"""Fresh installs only. Never synchronize over a musician's bank."""
import argparse
from pathlib import Path
import struct
from tempfile import TemporaryDirectory


def check_card(sd):
    synths = sd / 'System/Synths'
    patches = synths / 'Patches'
    if not synths.is_dir() or synths.is_symlink() or patches.is_symlink():
        raise ValueError(f'Expected a Tracker card with a System/Synths directory: {sd}')
    for target in (synths / '._TRASH.psyn', patches / '._TRASH'):
        if target.exists():
            raise ValueError(f'Existing card metadata: {target}')
    for path in synths.iterdir():
        if path.name.startswith('.') or path.suffix.lower() != '.psyn':
            continue
        if path.stem.upper() in ('MACRO', 'TRASH'):
            raise ValueError(f'Back up and remove {path} first. MACRO and TRASH share ID 700.')
        with path.open('rb') as f:
            header = f.read(128)
        if len(header) != 128 or header[:4] != b'PSYN':
            raise ValueError(f'Cannot check instrument ID: {path}')
        # CE PsynHeader.type_id_play_tracker (little endian, byte offset 10).
        if struct.unpack_from('<H', header, 10)[0] == 700:
            raise ValueError(f'{path} already uses Tracker instrument ID 700.')
    if patches.exists() and any(p.name.upper() == 'TRASH' for p in patches.iterdir()):
        raise ValueError('Back up and move the existing TRASH bank first. No patches replaced.')
    return synths


def copy_verified(source, dest):
    data = source.read_bytes()
    with dest.open('xb') as f:
        f.write(data)
    if dest.read_bytes() != data:
        raise OSError(f'Verification failed: {dest}')


def remove_sidecar(created):
    # macOS may create a ._ companion even for a plain byte write on FAT.
    # Only inspect the exact paths this install created.
    sidecar = created.with_name('._' + created.name)
    if sidecar.exists():
        if sidecar.read_bytes()[:4] != b'\x00\x05\x16\x07':
            raise ValueError(f'Unexpected sidecar: {sidecar}')
        sidecar.unlink()


def install(sd, build):
    synths = check_card(sd)
    bank = build / 'presets/TRASH'
    patches = list(bank.glob('*/*.patch'))
    if len(patches) != 384:
        raise ValueError('Expected 384 TRASH patches; run make presets first.')
    # The loader cannot see the staged binary. Only activate it after the bank
    # is complete. No rsync, metadata copies or cleanup of other synths.
    with TemporaryDirectory(dir=synths, prefix='.trash-install-') as tmp:
        stage = Path(tmp)
        copy_verified(build / 'TRASH.psyn', stage / 'plugin.tmp')
        for source in patches:
            dest = stage / 'bank' / source.relative_to(bank)
            dest.parent.mkdir(parents=True, exist_ok=True)
            copy_verified(source, dest)
            remove_sidecar(dest)
        for folder in {p.parent.name for p in patches}:
            remove_sidecar(stage / 'bank' / folder)
        remove_sidecar(stage / 'bank')
        remove_sidecar(stage / 'plugin.tmp')
        check_card(sd)
        (synths / 'Patches').mkdir(exist_ok=True)
        (stage / 'bank').rename(synths / 'Patches/TRASH')
        (stage / 'plugin.tmp').rename(synths / 'TRASH.psyn')
        remove_sidecar(synths / 'Patches/TRASH')
        remove_sidecar(synths / 'TRASH.psyn')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sd', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    try:
        if args.check:
            check_card(args.sd)
        else:
            install(args.sd, Path(__file__).resolve().parents[1] / 'build')
            print('Installed TRASH.psyn and 384 patches. Safely eject the card.')
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
