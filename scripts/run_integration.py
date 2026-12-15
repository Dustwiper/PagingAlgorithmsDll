#!/usr/bin/env python3
"""Run integration suites and produce auditable UTF-8 CSV/Markdown reports.
No external Python packages. Linux only; existing shared library is required.
"""
import argparse
import csv
import datetime as dt
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = [
    ('Сравнение FIFO и LRU', 'FIFO: 3 прерывания, LRU: 2; 7 записей; полная история'),
    ('Один кадр памяти', 'FIFO/LRU: 4 прерывания; 7 записей; итог [1]'),
    ('Десять кадров памяти', 'FIFO/LRU: 3 прерывания; 6 записей; полная история'),
    ('Пустая начальная память', 'FIFO: 4, LRU: 5 прерываний; 7 записей; полная история'),
    ('Пустая очередь запросов', 'FIFO/LRU: 0 прерываний; 1 итоговая запись [5,6]'),
    ('30 запросов', 'FIFO: 24, LRU: 26 прерываний; 31 запись; полная история'),
    ('Знаковые номера страниц и границы int32', 'FIFO/LRU: 5 прерываний; 7 записей; полная история'),
    ('Повторное моделирование', '4 ответа полностью совпадают с соответствующими эталонами'),
    ('Ноль кадров', 'HTTP 200; FIFO/LRU: ZERO_MEMORY_FRAMES, output=null'),
    ('Более 10 кадров', 'HTTP 200; FIFO/LRU: MEMORY_LIMIT_EXCEEDED, output=null'),
    ('Превышение вместимости', 'HTTP 200; FIFO/LRU: EXCEEDED_MEMORY, output=null'),
    ('Дублирование начальных страниц', 'HTTP 200; FIFO/LRU: DUPLICATE_PAGES, output=null'),
    ('Более 30 запросов', 'HTTP 200; FIFO/LRU: QUERY_LIMIT_EXCEEDED, output=null'),
    ('Выход за диапазон C.int', 'HTTP 200; FIFO/LRU: PAGE_OUT_OF_RANGE, output=null'),
    ('Доступность сервера', 'HTTP 200; application/json; status=ok'),
    ('Невалидный JSON', 'HTTP 400; BAD_REQUEST'),
    ('Пустое тело запроса', 'HTTP 400; BAD_REQUEST'),
    ('JSON null', 'HTTP 400; BAD_REQUEST'),
    ('Несовместимый тип данных', 'HTTP 400; BAD_REQUEST'),
    ('Несуществующий маршрут', 'HTTP 404; text/plain'),
    ('Неподдерживаемый метод', 'HTTP 405; text/plain; Allow=POST'),
    ('Тело запроса размером 4097 байт', 'HTTP 413; REQUEST_TOO_LARGE'),
    ('Неподдерживаемый Content-Type', 'HTTP 415; UNSUPPORTED_MEDIA_TYPE'),
    ('Конкурентные запросы', '24/24 полных ответа совпадают с эталонами'),
    ('Qt: доступность сервера', 'Один healthReceived, нет requestFailed'),
    ('Qt: отправка моделирования', 'FIFO: 3, LRU: 2 прерывания; по 7 записей; верные итоговые состояния'),
    ('Qt: десериализация истории', 'Все 7 записей каждого алгоритма полностью совпадают с эталоном'),
    ('Qt: ошибки алгоритмов', 'FIFO/LRU: DUPLICATE_PAGES; непустые сообщения; нет истории'),
    ('Qt: недоступный сервер', 'Один requestFailed, нет healthReceived'),
    ('Qt: смена порта', 'Один клиент успешно обращается к двум реальным серверам на разных портах'),
    ('Qt: восстановление связи', 'Успех до остановки, ошибка при остановке, успех после перезапуска'),
    ('Qt: частичный успех (управляемый ответ)', 'FIFO: 2 записи, 1 прерывание; LRU: INTERNAL_ERROR'),
]

def test_id(name):
    if name == 'TestHealth':
        return 'INT-15'
    match = re.match(r'^(?:Test)?INT(\d{2})_', name)
    return f'INT-{match.group(1)}' if match else None


def run(command, cwd, env, out, err, timeout=180):
    print('+', ' '.join(map(str, command)), flush=True)
    try:
        with out.open('w', encoding='utf-8') as stdout, err.open('w', encoding='utf-8') as stderr:
            return subprocess.run([str(x) for x in command], cwd=cwd, env=env,
                                  stdout=stdout, stderr=stderr, timeout=timeout).returncode
    except (OSError, subprocess.TimeoutExpired) as exc:
        with err.open('a', encoding='utf-8') as stream:
            stream.write(f'\n{exc}\n')
        print(f'Ошибка запуска: {exc}', file=sys.stderr)
        return 1


def parse_go(path):
    records = {}
    if not path.exists():
        return records
    for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
        try:
            event = json.loads(line)
        except json.JSONDecodeError:
            continue
        ident = test_id(event.get('Test', ''))
        if not ident:
            continue
        record = records.setdefault(ident, {'status': 'NOT RUN', 'actual': '', 'ms': '', 'detail': []})
        action = event.get('Action')
        if action in ('pass', 'fail', 'skip'):
            record['status'] = action.upper()
            if 'Elapsed' in event:
                record['ms'] = f"{event['Elapsed'] * 1000:g}"
        if action == 'output':
            msg = event.get('Output', '').strip()
            if 'REPORT {' in msg:
                try:
                    item = json.loads(msg.split('REPORT ', 1)[1])
                    if item.get('id') == ident:
                        record['actual'] = item['actual']
                except (json.JSONDecodeError, KeyError):
                    pass
            elif not msg.startswith(('===', '---')):
                record['detail'].append(msg)
    return records


def parse_qt(xml, plain):
    records = {}
    if xml.exists():
        try:
            tree = ET.parse(xml)
            for case in tree.iter('testcase'):
                ident = test_id(case.get('name', ''))
                if not ident:
                    continue
                fail = case.find('failure')
                if fail is None:
                    fail = case.find('error')
                skipped = case.find('skipped')
                status = 'FAIL' if fail is not None else 'SKIP' if skipped is not None else 'PASS'
                details = [] if fail is None else [fail.get('message', ''), fail.text or '']
                elapsed = case.get('time')
                try:
                    ms = f'{float(elapsed) * 1000:g}' if elapsed is not None else ''
                except ValueError:
                    ms = ''
                records[ident] = {'status': status, 'actual': '', 'ms': ms, 'detail': details}
        except ET.ParseError as exc:
            print(f'Неполный JUnit XML: {exc}', file=sys.stderr)
    if plain.exists():
        for line in plain.read_text(encoding='utf-8', errors='replace').splitlines():
            match = re.search(r'REPORT\s+(INT-\d{2})\s+(.*)', line)
            if match and match.group(1) in records:
                records[match.group(1)]['actual'] = match.group(2).strip()
    return records


def write_reports(directory, records, notes):
    header = ['ID', 'Уровень', 'Проверка', 'Ожидаемый результат', 'Фактический результат', 'Время, мс', 'Заключение']
    rows = []
    for index, (name, expected) in enumerate(MANIFEST, 1):
        ident = f'INT-{index:02}'
        record = records.get(ident, {})
        status = record.get('status', 'NOT RUN')
        actual = record.get('actual') or '; '.join(x for x in record.get('detail', []) if x) or '—'
        if status == 'FAIL' and record.get('actual'):
            extra = '; '.join(x for x in record.get('detail', []) if x)
            if extra:
                actual += '; ' + extra
        rows.append([ident, 'Go API' if index <= 24 else 'Qt / fixture' if index == 32 else 'Qt / Go', name, expected, actual, record.get('ms', '') or '—', status])
    with (directory / 'integration_results.csv').open('w', encoding='utf-8-sig', newline='') as stream:
        writer = csv.writer(stream, delimiter=';')
        writer.writerow(header)
        writer.writerows(rows)
    counts = {status: sum(row[-1] == status for row in rows) for status in ('PASS', 'FAIL', 'SKIP', 'NOT RUN')}
    def escape(value):
        return str(value).replace('|', '\\|').replace('\r', ' ').replace('\n', ' ')
    with (directory / 'integration_results.md').open('w', encoding='utf-8') as stream:
        stream.write('# Протокол интеграционного тестирования\n\n')
        stream.write(f'Дата: {dt.datetime.now().astimezone().isoformat(timespec="seconds")}\n\n')
        stream.write(' | '.join(f'{key}: {value}' for key, value in counts.items()) + '\n\n')
        stream.write('Время относится к тестовой функции, а не только к сетевому запросу. Значение 0 может означать округление средствами Go.\n\n')
        stream.write('\n'.join(f'- {note}' for note in notes) + '\n\n')
        stream.write('| ' + ' | '.join(header) + ' |\n')
        stream.write('| ' + ' | '.join(['---'] * len(header)) + ' |\n')
        for row in rows:
            stream.write('| ' + ' | '.join(map(escape, row)) + ' |\n')
    print(' '.join(f'{key}={value}' for key, value in counts.items()))
    print(directory / 'integration_results.csv')
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--go-only', action='store_true', help='run server tests only')
    parser.add_argument('--library-dir', type=Path, default=ROOT / 'build', help='directory containing the existing shared library (cgo still links from root/build)')
    args = parser.parse_args()
    stamp = dt.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
    directory = ROOT / 'test_reports' / stamp
    directory.mkdir(parents=True)
    env = os.environ.copy()
    env['LD_LIBRARY_PATH'] = str(args.library_dir.resolve()) + (':' + env['LD_LIBRARY_PATH'] if env.get('LD_LIBRARY_PATH') else '')
    env['CGO_ENABLED'] = '1'
    notes = [f'Платформа: {platform.platform()}', 'INT-32: проверка клиентской обработки искусственного HTTP-ответа; ошибка в реальной библиотеке не вызывается.']
    if not (ROOT / 'build' / 'libPaging_Algorithm_lib.so').exists():
        notes.append('Библиотека build/libPaging_Algorithm_lib.so отсутствует; сначала соберите CMake-цель Paging_Algorithm_lib.')
        write_reports(directory, {}, notes)
        return 1
    go_log = directory / 'go.jsonl'
    go_status = run(['go', 'test', '-v', '-count=1', '-json', '-timeout=90s', './integration'], ROOT / 'server', env, go_log, directory / 'go.stderr.log')
    records = parse_go(go_log)
    notes.append(f'go test: код завершения {go_status}; исходный журнал go.jsonl.')
    qt_status = 0
    if args.go_only:
        notes.append('Запрошен режим --go-only; клиентские проверки не выполнялись.')
    else:
        binary = directory / 'PagingServer'
        build_server = run(['go','build','-o',binary,'./cmd/server'], ROOT / 'server', env, directory / 'server_build.log', directory / 'server_build.stderr.log')
        qt_build = ROOT / 'client' / 'build-integration'
        configure = run(['cmake','-S',ROOT/'client'/'tests','-B',qt_build,'-DCMAKE_BUILD_TYPE=Release'], ROOT, env, directory / 'qt_configure.log', directory / 'qt_configure.stderr.log')
        compile_status = run(['cmake','--build',qt_build,'--parallel','2'], ROOT, env, directory / 'qt_build.log', directory / 'qt_build.stderr.log') if configure == 0 else 1
        if build_server == configure == compile_status == 0:
            env['PAGING_SERVER_BIN'] = str(binary)
            xml = directory / 'qt.junit.xml'
            plain = directory / 'qt.txt'
            qt_status = run([qt_build/'PagingClientIntegrationTests','-o',f'{plain},txt','-o',f'{xml},junitxml'], ROOT, env, directory / 'qt.stdout.log', directory / 'qt.stderr.log', timeout=300)
            records.update(parse_qt(xml,plain))
            notes.append(f'Qt Test: код завершения {qt_status}; исходные журналы qt.junit.xml и qt.txt.')
        else:
            qt_status = 1
            notes.append(f'Qt Test не запущен: сборка сервера={build_server}, конфигурация Qt={configure}, сборка Qt={compile_status}. См. *.log.')
        if binary.exists():
            binary.unlink()  # logs and reports are the deliverables, not temporary executables
    counts = write_reports(directory, records, notes)
    expected_pass = 24 if args.go_only else 32
    return 0 if go_status == qt_status == 0 and counts['PASS'] == expected_pass else 1

if __name__ == '__main__':
    raise SystemExit(main())
