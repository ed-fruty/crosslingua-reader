"""
PlatformIO pre-build script: turn upstream's CROSSPOINT_VERSION into the CrossLingua one.

Environments whose build_flags carry upstream's version get it rewritten:
  2.0.0             ->  1.7.0+crosspoint.2.0.0
  2.0.0-rc+05c6cf8  ->  1.7.0-rc+crosspoint.2.0.0.05c6cf8
Development builds get theirs from git_branch.py:
  1.7.0-dev-main-05c6cf8+crosspoint.2.0.0
"""

FLAG = '-DCROSSPOINT_VERSION='


def product_version(crosslingua, crosspoint, version):
    """Translate an upstream version string; one that does not start with *crosspoint* is returned as is."""
    if not version.startswith(crosspoint):
        return version
    suffix, _, metadata = version[len(crosspoint):].partition('+')
    return f'{crosslingua}{suffix}+crosspoint.{crosspoint}' + (f'.{metadata}' if metadata else '')


def inject_version(env):
    config = env.GetProjectConfig()
    versions = config.get('crosslingua', 'version'), config.get('crosspoint', 'version')
    # git_branch.py runs next and passes the development version it builds through this.
    env['CROSSLINGUA_VERSION'] = lambda version: product_version(*versions, version)
    env['BUILD_FLAGS'] = [
        FLAG + f'\\"{product_version(*versions, flag[len(FLAG):].strip(chr(92) + chr(34)))}\\"'
        if flag.startswith(FLAG) else flag
        for flag in env['BUILD_FLAGS']
    ]


try:
    Import('env')           # noqa: F821  # type: ignore[name-defined]
except NameError:
    # Run directly: self-check.
    for upstream, expected in {
        '2.0.0': '1.7.0+crosspoint.2.0.0',
        '2.0.0-x4pro': '1.7.0-x4pro+crosspoint.2.0.0',
        '2.0.0-rc+05c6cf8': '1.7.0-rc+crosspoint.2.0.0.05c6cf8',
        '2.0.0-dev-main-05c6cf8': '1.7.0-dev-main-05c6cf8+crosspoint.2.0.0',
        'dev-simulator': 'dev-simulator',
    }.items():
        assert product_version('1.7.0', '2.0.0', upstream) == expected, upstream
    print('ok')
else:
    inject_version(env)     # noqa: F821  # type: ignore[name-defined]
