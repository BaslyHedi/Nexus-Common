#!/usr/bin/env python3
"""Generate the table and the constants of the MQTT topics from proto/topics.yaml (SW-27, SW-29).

    python3 generator/topics.py --check       # exits 1 when a source is wrong or docs/mqtt-topics.md is stale
    python3 generator/topics.py --write       # regenerates docs/mqtt-topics.md
    python3 generator/topics.py --cpp PATH    # writes the C++ header, which is not committed
    python3 generator/topics.py --rust PATH   # writes the Rust module, which is not committed

Needs PyYAML. It compares the enums of drive.proto with the CAN matrix too. protoc generates the messages.
"""
import argparse
import re
import sys
from pathlib import Path

import generate
from generate import MatrixError

ROOT = generate.ROOT
TOPICS = ROOT / 'proto' / 'topics.yaml'
PROTO = ROOT / 'proto' / 'nexus' / 'v1' / 'drive.proto'
TABLE = ROOT / 'docs' / 'mqtt-topics.md'

TOPIC = re.compile(r'nexus/(source|request|state)(/[a-z][a-z0-9-]*)+')
NOT_RETAINED = ('nexus/source/', 'nexus/request/', 'nexus/state/mode-answer')   # SW-27: a command is never kept
GENERATED = 'Generated from proto/topics.yaml by generator/topics.py: do not edit.'


def load(text):
    try:
        return generate.yaml.load(text, Loader=generate.Loader)
    except generate.yaml.YAMLError as error:
        raise MatrixError(str(error)) from error


def proto_messages(proto):
    return re.findall(r'^message (\w+)', proto, re.M)


def proto_enum(proto, name):
    """The names of an enum without their prefix, in lower case, each with its number."""
    body = re.search(rf'^enum {name} \{{(.*?)^\}}', proto, re.M | re.S)
    if not body:
        raise MatrixError(f'drive.proto: no enum {name}')
    prefix = re.sub(r'(?<!^)(?=[A-Z])', '_', name).upper() + '_'
    return {k.removeprefix(prefix).lower(): int(v) for k, v in re.findall(r'^\s*(\w+) = (\d+);', body[1], re.M)}


def validate(topics, proto):
    generate._fields('file', topics, ('topics',))
    generate._entries('topics', topics['topics'], ('topic', 'message', 'from', 'to', 'qos', 'retained', 'description'),
                      'topic', ('period_ms',))
    messages = proto_messages(proto)
    for key, entry in topics['topics'].items():
        where = f'topics.{key}'
        generate._text(f'{where}.topic', entry['topic'], TOPIC)
        generate._text(f'{where}.from', entry['from'])
        generate._text(f'{where}.to', entry['to'])
        generate._integer(f'{where}.qos', entry['qos'], 0, 1)
        if type(entry['retained']) is not bool:
            raise MatrixError(f'{where}.retained: expected true or false')
        if entry['retained'] and entry['topic'].startswith(NOT_RETAINED):
            raise MatrixError(f'{where}: a request or an answer is never retained')
        if 'period_ms' in entry:
            generate._integer(f'{where}.period_ms', entry['period_ms'], 1, 60000)
        if entry['message'] not in messages:
            raise MatrixError(f'{where}: drive.proto has no message {entry["message"]}')
    unused = set(messages) - {v['message'] for v in topics['topics'].values()}
    if unused:
        raise MatrixError(f'drive.proto: no topic for {", ".join(sorted(unused))}')


def compare(proto, matrix):
    """The names of the matrix are in drive.proto, each with its number plus one: zero means that nothing was sent."""
    signals = matrix['messages']['motion_state']['signals']
    for enum, zero, values in (('Mode', 'unknown', signals['mode']['values']),
                               ('StopReason', 'unspecified', signals['stop_reason']['values']),
                               ('Fault', 'unspecified', {k: v['bit'] for k, v in matrix['faults'].items()})):
        expected = {zero: 0, **{k: v + 1 for k, v in values.items()}}
        found = proto_enum(proto, enum)
        if found != expected:
            wrong = sorted(k for k in expected.keys() | found.keys() if expected.get(k) != found.get(k))
            raise MatrixError(f'drive.proto: the enum {enum} differs from the CAN matrix in {", ".join(wrong)}')


def cpp(topics):
    lines = [f'/* {GENERATED} */', '#ifndef NEXUS_TOPICS_HPP', '#define NEXUS_TOPICS_HPP', '',
             'namespace nexus::topics {', '',
             'struct Topic {', '    const char* name;', '    int qos;', '    bool retained;', '};', '']
    for key, v in topics['topics'].items():
        name = 'k' + ''.join(part.capitalize() for part in key.split('_'))
        lines += [f'/* {v["message"]}: {v["description"]} */',
                  f'inline constexpr Topic {name}{{"{v["topic"]}", {v["qos"]}, {str(v["retained"]).lower()}}};']
    return '\n'.join(lines + ['', '}  /* namespace nexus::topics */', '', '#endif', ''])


def rust(topics):
    lines = [f'// {GENERATED}', '', '#[derive(Debug, Clone, Copy, PartialEq, Eq)]', 'pub struct Topic {',
             '    pub name: &\'static str,', '    pub qos: u8,', '    pub retained: bool,', '}', '']
    for key, v in topics['topics'].items():
        lines += [f'/// {v["message"]}: {v["description"]}',
                  f'pub const {key.upper()}: Topic = Topic {{ name: "{v["topic"]}", qos: {v["qos"]}, '
                  f'retained: {str(v["retained"]).lower()} }};']
    return '\n'.join(lines + [''])


def table(topics):
    lines = [f'<!-- {GENERATED} -->', '# MQTT topics', '',
             'The source is [`proto/topics.yaml`](../proto/topics.yaml), the messages are in '
             '[`drive.proto`](../proto/nexus/v1/drive.proto); the decisions are SW-27 and SW-29 in Nexus-Platform.', '',
             '| Topic | Message | From | To | Sent | QoS | Retained | Content |', '|' + '---|' * 8]
    for v in topics['topics'].values():
        sent = f'each {v["period_ms"]} ms' if 'period_ms' in v else 'on an event'
        lines.append(f'| `{v["topic"]}` | `{v["message"]}` | {v["from"]} | {v["to"]} | {sent} | {v["qos"]} | '
                     f'{"yes" if v["retained"] else "-"} | {v["description"]} |')
    return '\n'.join(lines + [''])


def main():
    parser = argparse.ArgumentParser(description='Generate the outputs of the MQTT topics.')
    parser.add_argument('--check', action='store_true', help='fail when docs/mqtt-topics.md is stale')
    parser.add_argument('--write', action='store_true', help='regenerate docs/mqtt-topics.md')
    parser.add_argument('--cpp', type=Path, metavar='PATH', help='write the C++ header')
    parser.add_argument('--rust', type=Path, metavar='PATH', help='write the Rust module')
    args = parser.parse_args()
    if not (args.check or args.write or args.cpp or args.rust):
        parser.error('nothing to do: give --check, --write, --cpp or --rust')

    try:
        topics = load(TOPICS.read_text(encoding='utf-8'))
        proto = PROTO.read_text(encoding='utf-8')
        validate(topics, proto)
        compare(proto, generate.load(generate.MATRIX.read_text(encoding='utf-8')))
    except MatrixError as error:
        sys.exit(f'FAIL {error}')
    if args.write:
        TABLE.write_text(table(topics), encoding='utf-8')
    if args.check and (not TABLE.exists() or TABLE.read_text(encoding='utf-8') != table(topics)):
        sys.exit(f'FAIL {TABLE.relative_to(ROOT)} is stale: run generator/topics.py --write')
    for path, text in ((args.cpp, cpp), (args.rust, rust)):
        if path:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text(topics), encoding='utf-8')
    print(f'ok: {len(topics["topics"])} MQTT topics')


if __name__ == '__main__':
    main()
