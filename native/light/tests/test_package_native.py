"""Exercise packaging provenance against real temporary Git checkouts."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from package_native import validate_release


class ReleaseValidationTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name) / 'source'
        self.build = Path(self.temporary.name) / 'build'
        self.root.mkdir()
        self.build.mkdir()
        lock_path = self.root / 'native/light/toolchain-lock.json'
        lock_path.parent.mkdir(parents=True)
        lock_path.write_text(json.dumps({
            'source_base': 'upstream-pin', 'build_codeblocks': 'project-pin',
            'winlibs': 'libraries-pin',
        }))
        self.git('init', '-q')
        self.git('add', '.')
        self.git('-c', 'user.name=Build Test', '-c', 'user.email=build@example.invalid',
                 'commit', '-qm', 'Initial source')
        executable = b'fixture executable'
        (self.build / 'retrocycles.exe').write_bytes(executable)
        self.manifest = {
            'variant': 'Light', 'configuration': 'Release', 'architecture': 'x86',
            'smoke_driver': False, 'modified_source': False,
            'executable': 'retrocycles.exe', 'sha256': hashlib.sha256(executable).hexdigest(),
            'source_revision': self.git('rev-parse', 'HEAD').strip(),
            'upstream_commit': 'upstream-pin', 'build_codeblocks': 'project-pin',
            'winlibs': 'libraries-pin',
        }

    def git(self, *args):
        return subprocess.check_output(['git', '-C', str(self.root), *args], text=True)

    def validate(self):
        (self.build / 'build-manifest.json').write_text(json.dumps(self.manifest))
        return validate_release(self.build, 'Light', self.root)

    def test_clean_matching_release(self):
        self.assertEqual(self.validate(), self.manifest)

    def test_nonrelease_builds_are_rejected(self):
        for field, value in [('smoke_driver', True), ('modified_source', True),
                             ('configuration', 'Debug'), ('variant', 'Classic'),
                             ('architecture', 'x64'), ('executable', '../other.exe'),
                             ('smoke_driver', 0)]:
            with self.subTest(field=field, value=value):
                original = self.manifest[field]
                self.manifest[field] = value
                with self.assertRaisesRegex(RuntimeError, 'Not a clean release'):
                    self.validate()
                self.manifest[field] = original

    def test_new_commit_requires_rebuild(self):
        self.git('-c', 'user.name=Build Test', '-c', 'user.email=build@example.invalid',
                 'commit', '--allow-empty', '-qm', 'Next source')
        with self.assertRaisesRegex(RuntimeError, 'Build is stale'):
            self.validate()

    def test_dirty_tracked_source_is_rejected(self):
        path = self.root / 'native/light/toolchain-lock.json'
        path.write_text(path.read_text() + '\n')
        with self.assertRaisesRegex(RuntimeError, 'uncommitted changes'):
            self.validate()

    def test_untracked_source_is_rejected(self):
        (self.root / 'untracked.cpp').write_text('// new source\n')
        with self.assertRaisesRegex(RuntimeError, 'uncommitted changes'):
            self.validate()

    def test_wrong_dependency_revision_is_rejected(self):
        for field in ['upstream_commit', 'build_codeblocks', 'winlibs']:
            with self.subTest(field=field):
                original = self.manifest[field]
                self.manifest[field] = 'wrong-pin'
                with self.assertRaisesRegex(RuntimeError, 'dependency differs'):
                    self.validate()
                self.manifest[field] = original

    def test_changed_executable_is_rejected(self):
        (self.build / 'retrocycles.exe').write_bytes(b'changed executable')
        with self.assertRaisesRegex(RuntimeError, 'Executable SHA256'):
            self.validate()


if __name__ == '__main__':
    unittest.main()
