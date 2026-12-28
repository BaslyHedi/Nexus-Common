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


class Validation(unittest.TestCase):
    def setUp(self):
        self.matrix = generate.load(generate.MATRIX.read_text(encoding='utf-8'))

    def rejects(self, message, change):
        matrix = copy.deepcopy(self.matrix)
        change(matrix)
        with self.assertRaisesRegex(generate.MatrixError, message):
            generate.validate(matrix)

    def test_duplicate_ids(self):
        self.rejects('already used by rt', lambda m: m['nodes']['linux'].update(id=10))
        self.rejects('already used by', lambda m: m['services']['file_read'].update(id=405))

    def test_ranges(self):
        self.rejects('0 to 127', lambda m: m['nodes']['rt'].update(id=128))
        self.rejects('0 to 8191', lambda m: m['subjects']['heartbeat'].update(id=8192))
        self.rejects('0 to 511', lambda m: m['services']['file_read'].update(id=512))
        self.rejects('not an integer', lambda m: m['nodes']['rt'].update(id=True))

    def test_tool_ids(self):
        self.rejects('diagnostic tools', lambda m: m['nodes']['rt'].update(id=127))
        self.rejects('diagnostic tools', lambda m: m['nodes']['tester'].update(id=30))

    def test_heartbeat_limits(self):
        self.rejects('1 to 1000', lambda m: m['heartbeat'].update(period_ms=1001))
        self.rejects('3000', lambda m: m['heartbeat'].update(offline_timeout_ms=5000))

    def test_fields(self):
        self.rejects('missing id', lambda m: m['nodes']['rt'].pop('id'))
        self.rejects('unknown rate', lambda m: m['bus'].update(rate=1))
        self.rejects('wrong form', lambda m: m.update(version='0.1'))
        self.rejects('wrong form', lambda m: m['services']['file_read'].update(type='uavcan.file.Read'))

    def test_timing(self):
        self.rejects('longer than a phase', lambda m: m['bus']['timing'].update(sjw=3))
        self.rejects('2 to 8', lambda m: m['bus']['timing'].update(phase_seg2=1))
        self.rejects('no whole prescaler', lambda m: m['nodes']['rt'].update(can_clock=25000000))

    def test_messages(self):
        self.rejects('not a node', lambda m: m['messages']['test_state'].update({'to': 'pi5'}))
        self.rejects('same node', lambda m: m['messages']['test_state'].update({'to': 'rt'}))
        self.rejects('0 to 6143', lambda m: m['messages']['test_state'].update(id=7000))
        self.rejects('already used by', lambda m: m['messages']['test_state'].update(id=1000))
        self.rejects('already used in subjects', lambda m: m['subjects']['heartbeat'].update(id=1000))

    def test_names_services_and_status_codes(self):
        self.rejects('wrong form', lambda m: m['nodes']['rt'].update(name='Nexus RT'))
        self.rejects('used twice', lambda m: m['nodes']['rt'].update(name='nexus.linux'))
        self.rejects('not a node', lambda m: m['services']['file_read'].update(server=['pi5']))
        self.rejects('list of nodes', lambda m: m['services']['file_read'].update(client='rt'))
        self.rejects('already used by idle', lambda m: m['status_codes']['crc_error'].update(code=0))
        self.rejects('0 to 255', lambda m: m['status_codes']['crc_error'].update(code=256))
        self.rejects('must be 0', lambda m: m['status_codes']['idle'].update(code=9))

    def test_signals(self):
        def signal(name, **values):
            return lambda m: m['messages']['motion_state']['signals'][name].update(values)
        self.rejects('already used by speed', signal('steering_angle', start=15))
        self.rejects('last one of a frame', signal('stop_counter', bits=5))
        self.rejects('0 to 3', signal('mode', values={'standby': 4}))
        self.rejects('used twice', signal('mode', values={'standby': 0, 'manual': 0}))
        self.rejects('0 to 255', signal('pack_voltage', invalid=256))
        self.rejects('above 0', signal('speed', factor=0))
        self.rejects('not a number', signal('speed', offset='5'))
        self.rejects('needs a unit', signal('stop_counter', factor=2))
        self.rejects('has its signals here', lambda m: m['messages']['motion_state'].pop('signals'))
        self.rejects('has its signals here', lambda m: m['messages']['test_state'].update(
            signals=m['messages']['motion_state']['signals']))

    def test_faults_and_commands(self):
        self.rejects('already used by', lambda m: m['faults']['wheel_stalled'].update(bit=0))
        self.rejects('0 to 23', lambda m: m['faults']['wheel_stalled'].update(bit=24))
        self.rejects('true or false', lambda m: m['faults']['wheel_stalled'].update(stops_vehicle='no'))
        self.rejects('of one length', lambda m: m['messages']['fault_state']['signals']['stored'].update(bits=16))
        self.rejects('1 to 32767', lambda m: m['commands']['enter_manual'].update(number=0))
        self.rejects('1 to 32767', lambda m: m['commands']['enter_manual'].update(number=65531))
        self.rejects('0 to 7', lambda m: m['commands']['emergency_stop'].update(priority=8))
        self.rejects('not a client of', lambda m: m['commands']['enter_manual'].update(client=['rt']))

    def test_key_written_twice(self):
        with self.assertRaisesRegex(generate.MatrixError, 'written twice'):
            generate.load('version: 0.1.0\nversion: 0.2.0\n')


class Values(unittest.TestCase):
    def setUp(self):
        self.matrix = generate.load(generate.MATRIX.read_text(encoding='utf-8'))

    def test_can_id_of_the_specification_example(self):
        # Cyphal Specification v1.0, heartbeat of node 42 at nominal priority.
        self.assertEqual(generate.message_can_id(self.matrix, 7509, 42), 0x107D552A)

    def test_can_ids_of_a_command(self):
        # Cyphal Specification v1.0, the GetInfo request of node 123 to node 42, then our own commands.
        self.assertEqual(generate.request_can_id(4, 430, 123, 42), 0x136B957B)
        self.assertEqual(generate.request_can_id(4, 435, 20, 10), 0x136CC514)
        self.assertEqual(generate.request_can_id(1, 435, 20, 10), 0x076CC514)

    def test_scaling(self):
        voltage = self.matrix['messages']['motion_state']['signals']['pack_voltage']
        self.assertAlmostEqual(generate.physical(voltage, 0), 5.0)
        self.assertAlmostEqual(generate.physical(voltage, 254), 17.7)
        self.assertEqual({k: generate.payload_size(v) for k, v in self.matrix['messages'].items() if 'signals' in v},
                         {'motion_request': 4, 'motion_state': 7, 'fault_state': 6})

    def test_each_define_is_written_once(self):
        names = [line.split()[1] for line in generate.header(self.matrix).splitlines() if line.startswith('#define')]
        self.assertEqual(len(names), len(set(names)))

    def test_bit_timing(self):
        nodes = self.matrix['nodes']
        self.assertEqual(generate.quanta(self.matrix), 16)
        self.assertEqual(generate.sample_point(self.matrix), 87.5)
        self.assertEqual(generate.prescaler(self.matrix, nodes['rt']), 3)
        self.assertEqual(generate.prescaler(self.matrix, nodes['linux']), 5)
        self.assertAlmostEqual(generate.tolerance(self.matrix), 0.485, places=3)


class Header(unittest.TestCase):
    SOURCE = '''#include "nexus_can_matrix.h"
#include "nexus_can_matrix.h"
#if NEXUS_CAN_NODE_RT != 10 || NEXUS_CAN_SUBJECT_HEARTBEAT != 7509 || NEXUS_CAN_BITRATE != 500000
#error "wrong value"
#endif
#if NEXUS_CAN_VERSION_MAJOR != PIN_MAJOR
#error "wrong CAN matrix version"
#endif
#if NEXUS_CAN_COMMAND_EMERGENCY_STOP != 3 || NEXUS_CAN_SIGNAL_MOTION_STATE_MODE_VALUE_FAULT != 2
#error "wrong value"
#endif
const float volt = 200 * NEXUS_CAN_SIGNAL_MOTION_STATE_PACK_VOLTAGE_FACTOR + NEXUS_CAN_SIGNAL_MOTION_STATE_PACK_VOLTAGE_OFFSET;
const char *name = NEXUS_CAN_REGISTER_VERSION_APPLICATION;
'''

    def compile(self, compiler, suffix, standard, major):
        if not shutil.which(compiler):
            self.skipTest(f'{compiler} is not installed')
        matrix = generate.load(generate.MATRIX.read_text(encoding='utf-8'))
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, 'nexus_can_matrix.h').write_text(generate.header(matrix), encoding='utf-8')
            source = Path(folder, f'use{suffix}')
            source.write_text(self.SOURCE, encoding='utf-8')
            return subprocess.run([compiler, f'-std={standard}', '-Wall', '-Wextra', '-Werror', '-ffreestanding',
                                   f'-DPIN_MAJOR={major}', '-fsyntax-only', str(source)],
                                  capture_output=True, text=True)

    def test_c_and_cpp(self):
        for compiler, suffix, standard in (('gcc', '.c', 'c99'), ('g++', '.cpp', 'c++17')):
            with self.subTest(compiler):
                major = generate.load(generate.MATRIX.read_text(encoding='utf-8'))['version'].split('.')[0]
                result = self.compile(compiler, suffix, standard, major)
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_a_version_mismatch_fails_the_build(self):
        result = self.compile('gcc', '.c', 'c99', 999)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('wrong CAN matrix version', result.stderr)


if __name__ == '__main__':
    unittest.main()
