"""Copy the Switch port's tracked sources into the public repository's working tree (BigTheftNX-4), keeping the
layout the build expects (ultimate/, tools/ultimate/, tools/regress/, docs/switch-port/). Only files git tracks here,
so nothing generated from the game (ultimate/app/generated*, untracked) and no game data can come along; then the
EXCLUDE rules below and a content check refuse game files and art that is not ours. Never deletes: a file that
exists in the target with other bytes stops the export (copy into an empty tree, or the same export again).
    python tools/ultimate/export_public_repo.py C:\\dev\\BigTheftNX-4 [--update]
--update (U53, beta 2): a file with other bytes is overwritten only when its public content is a blob of this
repository's history (an older export); a file edited in the public repository only is kept and listed."""
import fnmatch, hashlib, os, shutil, subprocess, sys

SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
ROOTS = ('ultimate', 'tools/ultimate', 'tools/regress', 'docs/switch-port', 'THIRD_PARTY_NOTICES.md')
EXCLUDE = (
    'ultimate/tools/switch/icon/katamari_icon.jpg',  # the base project's game cover art
    '*/tests/spirv-dumps/*', '*/tests/smolv-dumps/*',  # smol-v's test shaders from other games, not needed to build
    '*.xex', '*.xexp', '*.rpf', '*.img', '*.xma', '*.wtd', '*.wdr', '*.wft', '*.sco', '*.nro', '*.nso', '*.nsp',
    '*/deko3d_shaders.bin*', '*/pipeline_list.bin', '*/deko3d_variants.txt',
    'ultimate/app/generated*', 'ultimate/app/assets/*', 'ultimate/out/*',
    # this machine's test sessions (console packages with its paths) and its PC smoke run: not needed to build
    'tools/ultimate/run_packages/*', 'tools/regress/pc_smoke.ps1',
)
GAME_MAGIC = (b'XEX2', b'RPF2', b'RPF3', b'RPF4')  # Xbox 360 executables and RAGE archives


def tracked():
    out = subprocess.run(['git', '-C', SRC, 'ls-files', '-z', '--', *ROOTS], check=True, capture_output=True).stdout
    return [p for p in out.decode('utf-8').split('\0') if p]


def excluded(path):
    return any(fnmatch.fnmatch(path, pat) for pat in EXCLUDE)


def digest(p):
    with open(p, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def known_here(path):
    """U53 (--update): is this file's content a blob of this repository's history, i.e. an older export of ours?"""
    blob = subprocess.run(['git', '-C', SRC, 'hash-object', path], check=True, capture_output=True, text=True).stdout.strip()
    return subprocess.run(['git', '-C', SRC, 'cat-file', '-e', blob], capture_output=True).returncode == 0


def main(dst, update=False):
    files = [p for p in tracked() if not excluded(p)]
    assert files and not any(excluded(p) for p in files)
    copied = same = updated = 0
    kept = []
    for rel in files:
        src = os.path.join(SRC, rel)
        if not os.path.isfile(src):  # a tracked file deleted in the working tree: skip, never guess
            continue
        with open(src, 'rb') as f:
            head = f.read(4)
        assert head not in GAME_MAGIC, f'{rel}: game file content'
        out = os.path.join(dst, rel)
        if os.path.exists(out):
            if digest(out) == digest(src):
                same += 1
                continue
            if not update:
                sys.exit(f'{out} exists with other content: nothing more copied (export into a clean tree, or --update)')
            if not known_here(out):  # edited in the public repository only: never overwritten, merged by hand
                kept.append(rel)
                continue
            shutil.copy2(src, out)  # an older export of ours: the public repository's git keeps that version
            updated += 1
            continue
        os.makedirs(os.path.dirname(out), exist_ok=True)
        shutil.copy2(src, out)
        copied += 1
    print(f'{copied} files copied, {updated} updated, {same} already there, {len(tracked()) - len(files)} excluded by rule')
    for rel in kept:
        print(f'  KEPT (changed in the public repository only, merge by hand): {rel}')


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--update']
    main(args[0], update='--update' in sys.argv[1:])
