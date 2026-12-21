"""Validate the selected profile before building firmware."""
import sys
from pathlib import Path

Import("env")

sys.path.insert(0, str(Path(env.subst('$PROJECT_DIR')) / 'scripts'))
from model import get_profile, validate_layout

name = env.GetProjectOption('custom_odn_model')
profile = get_profile(name)
if env.subst('$PIOENV') not in (profile['boot_env'], profile['app_env'], profile['debug_env']):
    raise ValueError(f'Build environment does not belong to model {name}')
if env.GetProjectOption('board') != profile['board']:
    raise ValueError(f'PlatformIO board does not match model {name}')
validate_layout(profile)
