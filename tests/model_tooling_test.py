"""Verify model selection, image headers and fail-closed layout checks."""
import configparser
import contextlib
import io
import json
import os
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


def make_image(root, profile, name):
    core = Path(os.environ.get('PLATFORMIO_CORE_DIR', Path.home() / '.platformio'))
    prefix = core / 'packages' / profile['toolchain_package'] / 'bin' / profile['toolchain_prefix']
    source, obj, elf, binary = (root / (name + suffix) for suffix in ('.s', '.o', '.elf', '.bin'))
    source.write_text(f'''.section .text
.global odn_board_identity
.set odn_board_identity, {profile["board_id"]}
.word {profile["ram_end"]}
.word {profile["app_base"] + 0x101}
.space 328
''')
    subprocess.run([str(prefix) + 'as', str(source), '-o', str(obj)], check=True, capture_output=True)
    subprocess.run([str(prefix) + 'ld', '-Ttext', hex(profile['app_base']), str(obj), '-o', str(elf)], check=True, capture_output=True)
    subprocess.run([str(prefix) + 'objcopy', '-O', 'binary', str(elf), str(binary)], check=True, capture_output=True)
    return binary, elf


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
            for name in ('artnet-dmx2', 'test-board'):
                binary, elf = make_image(root, profiles[name], name)
                subprocess.run([sys.executable, str(root / 'scripts/pack-firmware.py'), str(binary),
                                '--model', name, '--application-elf', str(elf), '--output', str(root / (name + '.odn'))], check=True, capture_output=True)
                board_id = struct.unpack_from('<I', (root / (name + '.odn')).read_bytes(), 4)[0]
                self.assertEqual(board_id, profiles[name]['board_id'])
            mismatch = subprocess.run([sys.executable, str(root / 'scripts/pack-firmware.py'), str(root / 'test-board.bin'),
                                       '--model', 'artnet-dmx2', '--application-elf', str(root / 'test-board.elf'),
                                       '--output', str(root / 'bad.odn')], capture_output=True)
            self.assertNotEqual(mismatch.returncode, 0)
            self.assertFalse((root / 'bad.odn').exists())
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
            app, elf = make_image(root, profile, 'app')
            image, result = app.read_bytes(), root / 'out.odn'
            command = [sys.executable, 'scripts/pack-firmware.py', str(app), '--application-elf', str(elf), '--model']
            subprocess.run(command + ['artnet-dmx2', '--output', str(result)], cwd=ROOT, check=True, capture_output=True)
            magic, board, length, crc = struct.unpack('<4sIII', result.read_bytes()[:16])
            self.assertEqual((magic, board, length, crc),
                             (b'ODN1', profile['board_id'], len(image), zlib.crc32(image)))
            result.unlink()
            bad = subprocess.run(command + ['unknown', '--output', str(result)], cwd=ROOT, capture_output=True)
            self.assertNotEqual(bad.returncode, 0)
            self.assertFalse(result.exists())
            app.write_bytes(image[:-1] + bytes([image[-1] ^ 1]))
            altered = subprocess.run(command + ['artnet-dmx2', '--output', str(result)], cwd=ROOT, capture_output=True)
            self.assertNotEqual(altered.returncode, 0)
            self.assertFalse(result.exists())
            app.write_bytes(image)
            boot_profile = dict(profile, app_base=profile['flash_base'])
            boot, boot_elf = make_image(root, boot_profile, 'boot')
            install = root / 'install.hex'
            full = command + ['artnet-dmx2', '--output', str(result), '--bootloader', str(boot),
                              '--bootloader-elf', str(boot_elf), '--install', str(install)]
            subprocess.run(full, cwd=ROOT, check=True, capture_output=True)
            self.assertTrue(install.exists())
            result.unlink(); install.unlink()
            contents = boot.read_bytes()
            boot.write_bytes(contents[:-1] + bytes([contents[-1] ^ 1]))
            self.assertNotEqual(subprocess.run(full, cwd=ROOT, capture_output=True).returncode, 0)
            self.assertFalse(result.exists())
            self.assertFalse(install.exists())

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
