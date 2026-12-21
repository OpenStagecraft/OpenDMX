#!/usr/bin/env python3
"""Read and validate the model profiles in platformio.ini."""
import configparser
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
CONFIG = ROOT / 'platformio.ini'
NUMBER_FIELDS = ('board_id', 'flash_base', 'app_base', 'app_capacity',
                 'staging_record', 'ram_base', 'ram_end', 'boot_capacity',
                 'app_upload_capacity')
TEXT_FIELDS = ('name', 'board', 'board_header', 'boot_env', 'app_env',
               'debug_env', 'boot_linker', 'app_linker', 'openocd_interface',
               'openocd_target', 'openocd_program_script', 'framework_package',
               'framework_archive', 'toolchain_package', 'toolchain_prefix',
               'lwip_dependency', 'lwip_url', 'installation_description')


def load_profiles(config_path=CONFIG):
    config = configparser.ConfigParser(interpolation=None)
    if not config.read(config_path):
        raise ValueError(f'Cannot read model profiles: {config_path}')
    profiles, ids, environments = {}, set(), set()
    for section in config.sections():
        if not section.startswith('model:'):
            continue
        source = config[section]
        try:
            profile = {k: source[k].strip() for k in TEXT_FIELDS}
            profile.update({k: int(source[k].strip(), 0) for k in NUMBER_FIELDS})
        except (KeyError, ValueError) as exc:
            raise ValueError(f'Invalid profile {section}: {exc}') from exc
        name = profile['name']
        if not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', name):
            raise ValueError(f'Invalid model name: {name!r}')
        if name in profiles or profile['board_id'] in ids:
            raise ValueError(f'Duplicate model name or board ID: {name}')
        if not 0 <= profile['board_id'] <= 0xffffffff:
            raise ValueError(f'Invalid board ID: {name}')
        if not (profile['flash_base'] < profile['app_base'] and
                profile['boot_capacity'] == profile['app_base'] - profile['flash_base'] and
                profile['app_capacity'] == profile['app_upload_capacity'] and
                profile['app_base'] + profile['app_capacity'] <= profile['staging_record'] and
                profile['ram_base'] < profile['ram_end']):
            raise ValueError(f'Invalid memory layout: {name}')
        for key in ('boot_env', 'app_env', 'debug_env'):
            env = profile[key]
            if not re.fullmatch(r'[a-z0-9_]+', env) or env in environments or not config.has_section('env:' + env):
                raise ValueError(f'Invalid or duplicate {key}: {env}')
            environments.add(env)
        ref = '${' + section + '.'
        for key, linker, capacity in (('boot_env', 'boot_linker', 'boot_capacity'),
                                       ('app_env', 'app_linker', 'app_upload_capacity')):
            env_config = config['env:' + profile[key]]
            flags = env_config.get('build_flags', '')
            if (env_config.get('board') != ref + 'board}' or
                env_config.get('custom_odn_model') != ref + 'name}' or
                '-DODN_BOARD_HEADER=' not in flags or ref + 'board_header}' not in flags or
                '-DODN_BOARD_ID=' + ref + 'board_id}' not in flags or
                env_config.get('board_build.ldscript') != ref + linker + '}' or
                env_config.get('board_upload.maximum_size') != ref + capacity + '}'):
                raise ValueError(f'Environment {profile[key]} does not consistently select {section}')
        if config['env:' + profile['debug_env']].get('extends') != 'env:' + profile['app_env']:
            raise ValueError(f'Debug environment does not extend {profile["app_env"]}')
        profiles[name] = profile
        ids.add(profile['board_id'])
    if not profiles:
        raise ValueError('No model profiles defined')
    return profiles


def get_profile(name):
    profiles = load_profiles()
    if name not in profiles:
        raise ValueError(f'Unsupported model: {name}')
    return profiles[name]


def validate_layout(profile):
    """Fail closed while firmware and linker layout remain shared constants."""
    header = (ROOT / 'include/odn_flash.h').read_text()
    constants = {}
    for name in ('ODN_APP_BASE', 'ODN_APP_CAPACITY', 'ODN_STAGE_BASE'):
        match = re.search(r'^#define\s+' + name + r'\s+UINT32_C\((0x[0-9a-fA-F]+)\)', header, re.M)
        if not match:
            raise ValueError(f'Cannot determine firmware layout constant {name}')
        constants[name] = int(match.group(1), 0)
    if (profile['app_base'] != constants['ODN_APP_BASE'] or
        profile['app_capacity'] != constants['ODN_APP_CAPACITY'] or
        profile['staging_record'] != constants['ODN_STAGE_BASE'] + constants['ODN_APP_CAPACITY'] or
        profile['ram_base'] != 0x20000000 or profile['ram_end'] != 0x20010000):
        raise ValueError('Model layout differs from the current firmware; implement model-specific flash and vector validation first')
    for key, origin, size in (('boot_linker', profile['flash_base'], profile['boot_capacity']),
                              ('app_linker', profile['app_base'], profile['app_capacity'])):
        linker = (ROOT / profile[key]).read_text()
        match = re.search(r'rom\s*\(rx\)\s*:\s*ORIGIN\s*=\s*(0x[0-9a-fA-F]+)\s*,\s*LENGTH\s*=\s*(\d+)([Kk]?)', linker)
        if not match or int(match.group(1), 0) != origin or int(match.group(2)) * (1024 if match.group(3) else 1) != size:
            raise ValueError(f'Model layout does not match {profile[key]}')
        ram = re.search(r'ram\s*\(rwx\)\s*:\s*ORIGIN\s*=\s*(0x[0-9a-fA-F]+)\s*,\s*LENGTH\s*=\s*(\d+)([Kk]?)', linker)
        if not ram or int(ram.group(1), 0) != profile['ram_base'] or int(ram.group(2)) * (1024 if ram.group(3) else 1) != profile['ram_end'] - profile['ram_base']:
            raise ValueError(f'Model RAM layout does not match {profile[key]}')


def main(args):
    if args == ['matrix']:
        print(json.dumps({'include': [{'model': p['name'], 'boot_env': p['boot_env'], 'app_env': p['app_env']} for p in load_profiles().values()]}, separators=(',', ':')))
    elif args == ['default']:
        config = configparser.ConfigParser(interpolation=None)
        config.read(CONFIG)
        name = config.get('odn', 'default_model')
        get_profile(name)
        print(name)
    elif len(args) == 3 and args[0] == 'get':
        profile = get_profile(args[1])
        if args[2] not in profile:
            raise ValueError(f'Unknown profile field: {args[2]}')
        print(profile[args[2]])
    else:
        raise ValueError('Usage: model.py matrix | default | get MODEL FIELD')


if __name__ == '__main__':
    try:
        main(sys.argv[1:])
    except ValueError as error:
        print(error, file=sys.stderr)
        sys.exit(2)
