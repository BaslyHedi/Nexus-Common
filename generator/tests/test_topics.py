"""Run with: python3 -m unittest discover -s generator/tests"""
import copy
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import generate
import topics


class Topics(unittest.TestCase):
    def setUp(self):
        self.topics = topics.load(topics.TOPICS.read_text(encoding='utf-8'))
        self.proto = topics.PROTO.read_text(encoding='utf-8')
        self.matrix = generate.load(generate.MATRIX.read_text(encoding='utf-8'))

    def rejects(self, error, name, **values):
        changed = copy.deepcopy(self.topics)
        changed['topics'][name].update(values)
        with self.assertRaisesRegex(generate.MatrixError, error):
            topics.validate(changed, self.proto)

    def test_the_sources_are_valid(self):
        topics.validate(self.topics, self.proto)
        topics.compare(self.proto, self.matrix)

    def test_validation(self):
        self.rejects('never retained', 'request_motion', retained=True)
        self.rejects('never retained', 'source_operator_motion', retained=True)
        self.rejects('never retained', 'state_mode_answer', retained=True)
        self.rejects('0 to 1', 'state_mode', qos=2)
        self.rejects('already used by', 'state_mode', topic='nexus/state/motion')
        self.rejects('wrong form', 'state_mode', topic='nexus/state/#')
        self.rejects('no message Pose', 'state_mode', message='Pose')
        self.rejects('no topic for ModeState', 'state_mode', message='MotionState')

    def test_the_enums_follow_the_matrix(self):
        self.matrix['faults']['servo'] = {'bit': 3, 'stops_vehicle': False, 'description': 'New'}
        with self.assertRaisesRegex(generate.MatrixError, 'Fault differs .* servo'):
            topics.compare(self.proto, self.matrix)
        with self.assertRaisesRegex(generate.MatrixError, 'Mode differs .* manual'):
            topics.compare(self.proto.replace('MODE_MANUAL = 2;\n  MODE_FAULT', 'MODE_MANUAL = 7;\n  MODE_FAULT'), self.matrix)

    def build(self, tool, output, text, command):
        if not shutil.which(tool):
            self.skipTest(f'{tool} is not installed')
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, output)
            source.write_text(text, encoding='utf-8')
            result = subprocess.run([tool, *command, str(source)], cwd=folder, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_cpp_constants(self):
        check = ('static_assert(nexus::topics::kRequestEmergencyStop.qos == 1);\n'
                 'static_assert(nexus::topics::kStateMode.retained && !nexus::topics::kRequestMode.retained);\n')
        self.build('g++', 'topics.cpp', topics.cpp(self.topics) + check,
                   ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-fsyntax-only'])

    def test_rust_constants(self):
        self.build('rustc', 'topics.rs', topics.rust(self.topics), ['--crate-type=lib', '--emit=metadata'])

    def test_the_messages_compile(self):
        if not shutil.which('protoc'):
            self.skipTest('protoc is not installed')
        with tempfile.TemporaryDirectory() as folder:
            result = subprocess.run(['protoc', f'--proto_path={topics.ROOT / "proto"}', f'--descriptor_set_out={folder}/drive.pb',
                                     str(topics.PROTO)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stderr, '')


if __name__ == '__main__':
    unittest.main()
