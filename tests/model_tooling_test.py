"""Verify model selection, image headers and fail-closed layout checks."""
import configparser
import contextlib
import io
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import model


class ModelToolingTest(unittest.TestCase):
    def test_profiles_and_matrix_agree(self):
        profiles = model.load_profiles()
        matrix = json.loads(subprocess.check_output([sys.executable, 'scripts/model.py', 'matrix'], cwd=ROOT))
        self.assertEqual({x['model'] for x in matrix['include']}, set(profiles))
        for entry in matrix['include']:
            profile = profiles[entry['model']]
            model.validate_layout(profile)
            self.assertEqual(entry['app_env'], profile['app_env'])
            self.assertEqual(entry['boot_env'], profile['boot_env'])

    def test_incompatible_layout_is_rejected(self):
        profile = dict(model.get_profile('artnet-dmx2'))
        profile['staging_record'] += 2048
        with self.assertRaisesRegex(ValueError, 'layout differs'):
            model.validate_layout(profile)

    def test_two_profiles_produce_distinct_release_matrix_entries(self):
        config = configparser.ConfigParser(interpolation=None)
        config.read(ROOT / 'platformio.ini')
        profile = dict(config['model:artnet_dmx2'])
        profile.update(name='test-board', board_id='0x12345678',
                       boot_env='test_bootloader', app_env='test_starter', debug_env='test_debug')
        config['model:test_board'] = profile
        for old, new in (('artnet_dmx2_bootloader', 'test_bootloader'),
                         ('artnet_dmx2_starter', 'test_starter'),
                         ('artnet_dmx2_debug', 'test_debug')):
            config['env:' + new] = {key: value.replace('model:artnet_dmx2', 'model:test_board')
                                    .replace('env:artnet_dmx2_starter', 'env:test_starter')
                                    for key, value in config['env:' + old].items()}
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / 'platformio.ini'
            with path.open('w') as file:
                config.write(file)
            profiles = model.load_profiles(path)
            for name in ('scripts/model.py', 'scripts/pack-firmware.py', 'include/odn_flash.h',
                         'config/bootloader.ld', 'config/starter.ld'):
                destination = root / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(ROOT / name, destination)
            fake_image = bytearray(0x150)
            struct.pack_into('<II', fake_image, 0, profiles['test-board']['ram_end'], profiles['test-board']['app_base'] + 0x101)
            (root / 'app.bin').write_bytes(fake_image)
            for name in ('artnet-dmx2', 'test-board'):
                subprocess.run([sys.executable, str(root / 'scripts/pack-firmware.py'), str(root / 'app.bin'),
                                '--model', name, '--output', str(root / (name + '.odn'))], check=True, capture_output=True)
                board_id = struct.unpack_from('<I', (root / (name + '.odn')).read_bytes(), 4)[0]
                self.assertEqual(board_id, profiles[name]['board_id'])
        with mock.patch.object(model, 'load_profiles', return_value=profiles), contextlib.redirect_stdout(io.StringIO()) as output:
            model.main(['matrix'])
        entries = json.loads(output.getvalue())['include']
        self.assertEqual({item['model'] for item in entries}, {'artnet-dmx2', 'test-board'})
        self.assertEqual(next(item['app_env'] for item in entries if item['model'] == 'test-board'), 'test_starter')

    def test_duplicate_board_id_and_inconsistent_environment_are_rejected(self):
        config = configparser.ConfigParser(interpolation=None)
        config.read(ROOT / 'platformio.ini')
        original = dict(config['model:artnet_dmx2'])
        original['name'] = 'other-board'
        config['model:other'] = original
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'platformio.ini'
            with path.open('w') as file:
                config.write(file)
            with self.assertRaisesRegex(ValueError, 'Duplicate model name or board ID'):
                model.load_profiles(path)
            config.remove_section('model:other')
            config['env:artnet_dmx2_starter']['board'] = 'wrong-board'
            with path.open('w') as file:
                config.write(file)
            with self.assertRaisesRegex(ValueError, 'does not consistently select'):
                model.load_profiles(path)

    def test_packager_uses_profile_and_rejects_unknown_model(self):
        profile = model.get_profile('artnet-dmx2')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            image = bytearray(0x150)
            struct.pack_into('<II', image, 0, profile['ram_end'], profile['app_base'] + 0x101)
            app, result = root / 'app.bin', root / 'out.odn'
            app.write_bytes(image)
            command = [sys.executable, 'scripts/pack-firmware.py', str(app), '--model']
            subprocess.run(command + ['artnet-dmx2', '--output', str(result)], cwd=ROOT, check=True, capture_output=True)
            magic, board, length, crc = struct.unpack('<4sIII', result.read_bytes()[:16])
            self.assertEqual((magic, board, length, crc),
                             (b'ODN1', profile['board_id'], len(image), zlib.crc32(image)))
            result.unlink()
            bad = subprocess.run(command + ['unknown', '--output', str(result)], cwd=ROOT, capture_output=True)
            self.assertNotEqual(bad.returncode, 0)
            self.assertFalse(result.exists())

    def test_programming_dry_run_selects_model_and_rejects_unknown(self):
        profile = model.get_profile('artnet-dmx2')
        with tempfile.TemporaryDirectory() as tmp:
            image = Path(tmp) / 'install.hex'
            image.write_text(':00000001FF\n')
            command = [sys.executable, 'scripts/program-firmware.py', '--image', str(image), '--dry-run', '--model']
            result = subprocess.run(command + ['artnet-dmx2'], cwd=ROOT, check=True, capture_output=True, text=True)
            self.assertIn(profile['openocd_target'], result.stdout)
            self.assertIn(profile['openocd_program_script'], result.stdout)
            bad = subprocess.run(command + ['unknown'], cwd=ROOT, capture_output=True)
            self.assertNotEqual(bad.returncode, 0)


if __name__ == '__main__':
    unittest.main()
