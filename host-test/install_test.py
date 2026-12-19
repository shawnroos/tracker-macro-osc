"""Exercise fresh installs and refusal paths on a temporary card only."""
from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import install


def header(type_id):
    return struct.pack('<4s6xH116x', b'PSYN', type_id)


class CardTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.sd = Path(tmp.name) / 'card'
        self.synths = self.sd / 'System/Synths'
        self.synths.mkdir(parents=True)
        self.build = Path(tmp.name) / 'build'
        self.bank = self.build / 'presets/TRASH/01 Test'
        self.bank.mkdir(parents=True)
        (self.build / 'TRASH.psyn').write_bytes(header(700))
        (self.synths / 'OTHER.psyn').write_bytes(header(701))

    def test_refuse_conflicts(self):
        for name in ('MACRO.psyn', 'TRASH.psyn', 'renamed.PSYN'):
            path = self.synths / name
            path.write_bytes(header(700))
            with self.assertRaisesRegex(ValueError, '700'):
                install.check_card(self.sd)
            self.assertEqual(path.read_bytes(), header(700))
            path.unlink()
        personal = self.synths / 'Patches/TRASH/My Patch.patch'
        personal.parent.mkdir(parents=True)
        personal.write_bytes(b'personal')
        with self.assertRaisesRegex(ValueError, 'bank'):
            install.check_card(self.sd)
        self.assertEqual(personal.read_bytes(), b'personal')

    def test_only_remove_own_appledouble(self):
        unrelated = self.synths / '._OTHER.psyn'
        unrelated.write_bytes(bytes.fromhex('00051607'))
        companion = self.synths / '._plugin.tmp'
        companion.write_bytes(b'not metadata')
        with self.assertRaisesRegex(ValueError, 'Unexpected'):
            install.remove_sidecar(self.synths / 'plugin.tmp')
        self.assertEqual(companion.read_bytes(), b'not metadata')
        companion.write_bytes(bytes.fromhex('00051607'))
        install.remove_sidecar(self.synths / 'plugin.tmp')
        self.assertFalse(companion.exists())
        self.assertTrue(unrelated.exists())

    def test_stage_before_activation(self):
        for i in range(384):
            (self.bank / f'{i}.patch').write_bytes(str(i).encode())
        with patch.object(install, 'copy_verified', side_effect=[None, OSError('full')]):
            with self.assertRaisesRegex(OSError, 'full'):
                install.install(self.sd, self.build)
        self.assertEqual(list(self.synths.iterdir()), [self.synths / 'OTHER.psyn'])
        install.install(self.sd, self.build)
        self.assertEqual((self.synths / 'TRASH.psyn').read_bytes(), header(700))
        self.assertEqual((self.synths / 'OTHER.psyn').read_bytes(), header(701))
        dest = self.synths / 'Patches/TRASH/01 Test'
        self.assertEqual(len(list(dest.iterdir())), 384)
        for p in self.bank.iterdir():
            self.assertEqual((dest / p.name).read_bytes(), p.read_bytes())


if __name__ == '__main__':
    unittest.main()
