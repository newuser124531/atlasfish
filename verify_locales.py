#!/usr/bin/env python3
"""Validate the actual staged display/voice locale contract and custom strings."""
import argparse
import collections
import json
import pathlib
import re


def parse_catalogue(path):
    result = {}
    current = None
    for line in path.read_text(encoding='utf-8').splitlines():
        m = re.fullmatch(r'\s*\[([^\[\]]+)\]\s*', line)
        if m:
            current = m.group(1)
            if current in result:
                raise ValueError('Duplicate key: ' + current)
            result[current] = {}
        elif current and ' = ' in line:
            code, text = line.strip().split(' = ', 1)
            if code in result[current] or not text.strip():
                raise ValueError('Duplicate or empty translation: ' + current + '/' + code)
            result[current][code] = text
    return result


def placeholders(s):
    return collections.Counter(re.findall(r'%(?:\d+\$)?[@dsif]|%\d+', s))


def verify(locale_file, catalogue_file, qml_file, voices_file):
    rows = json.loads(locale_file.read_text(encoding='utf-8'))
    languages = {r['code']: r['name'] for r in rows}
    expected = {'en': 'English', 'pt': 'Português', 'ur': 'اردو', 'sw': 'Kiswahili'}
    if len(rows) != 47 or len(languages) != 47 or any(languages.get(k) != v for k, v in expected.items()):
        raise ValueError('Expected 47 distinct canonical display languages')
    if {'en-GB', 'en-US', 'pt-PT', 'pt-BR'} & set(languages):
        raise ValueError('Regional English/Portuguese choice leaked into display list')
    qml = qml_file.read_text(encoding='utf-8')
    options = re.findall(r'\{"code":"([^"]+)","name":"([^"]+)"\}', qml)
    if options != list(languages.items()):
        raise ValueError('QML selector differs from locale list')
    voices = json.loads(voices_file.read_text(encoding='utf-8'))
    voice_codes = {r['code'] for r in voices}
    if len(voices) != 26 or len(voice_codes) != 26 or not voice_codes <= set(languages):
        raise ValueError('Voice choices do not match display locale codes')
    data = parse_catalogue(catalogue_file)
    for code, text in data['cmf_swap_endpoints_label'].items():
        if text.count('↔') != 1 or '<->' in text:
            raise ValueError('Expected a bidirectional arrow in the route swap label: ' + code)
    storage = {k: v for k, v in data.items() if k.startswith('cmf_storage_')}
    if set(storage) != {'cmf_storage_title', 'cmf_storage_separate', 'cmf_storage_unavailable',
                       'cmf_storage_timetable_folder', 'cmf_storage_choose_folder', 'cmf_storage_summary',
                       'cmf_storage_move', 'cmf_storage_move_error', 'cmf_storage_restart'}:
        raise ValueError('Unexpected offline storage strings')
    # Only explicitly listed features may use the English fallback. Require
    # their existing translations even when a new language is added.
    basic = set(storage) | {'cmf_location_approximate_label', 'cmf_location_last_known_label'}
    navigation = {'cmf_choose_travel_mode', 'cmf_map_results', 'cmf_repeat_turn', 'cmf_review_turn'}
    linking = {
        'cmf_link_resume', 'cmf_link_wait_browser', 'cmf_link_verifying', 'cmf_link_callback_timeout',
        'cmf_link_connect', 'cmf_link_consent', 'cmf_link_edits',
        'cmf_link_existing', 'cmf_link_separate', 'cmf_link_separate_help',
        'cmf_link_connected', 'cmf_link_failed', 'cmf_link_registration',
        'cmf_link_rejected', 'cmf_link_mismatch', 'cmf_link_unlock', 'cmf_link_storage', 'cmf_link_mapcomplete',
    }
    local = basic | navigation | linking
    for key in sorted(local):
        required = {'en', 'es', 'pt'}
        if key in navigation or key in linking:
            required.update(('ca', 'de', 'fr'))
        values = data.get(key, {})
        missing = required.difference(values)
        if missing:
            raise ValueError('Missing translations for ' + key + ': ' + ', '.join(sorted(missing)))
        if not set(values) <= set(languages):
            raise ValueError('Invalid locale: ' + key)
        if any(placeholders(text) != placeholders(values['en']) for text in values.values()):
            raise ValueError('Placeholder mismatch: ' + key)
    core = {k: v for k, v in data.items() if k.startswith('cmf_') and k not in local}
    for key, values in core.items():
        if set(values) != set(languages):
            raise ValueError('Incomplete translations: ' + key)
        reference = placeholders(values['en'])
        for code, text in values.items():
            if placeholders(text) != reference:
                raise ValueError('Placeholder mismatch: ' + key + '/' + code)
    if len(core) != 159:
        raise ValueError(f'Expected 159 shared custom keys, found {len(core)}')
    reviews = {k: v for k, v in data.items() if k.startswith('rv_')}
    if len(reviews) != 31 or any(set(v) != set(languages) for v in reviews.values()):
        raise ValueError('Incomplete review translations')
    extra = {k: v for k, v in data.items() if not k.startswith(('cmf_', 'rv_'))}
    if len(extra) != 110 or any(set(v) != {'sw','ur'} for v in extra.values()):
        raise ValueError('Inherited override catalogue is incomplete')
    print(f'47 display locales; {len(core)} shared keys; all 26 voice codes match display choices.')
    print(f'{len(local)} feature labels verified with English fallback.')
    print(f'{len(core)*len(languages)} shared translation entries; {len(extra)*2} inherited Swahili/Urdu overrides.')
    return rows, data


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    for name in ('locales', 'catalogue', 'qml', 'voices'):
        p.add_argument(name, type=pathlib.Path)
    a = p.parse_args()
    try:
        verify(a.locales, a.catalogue, a.qml, a.voices)
    except (OSError, ValueError, KeyError, TypeError) as e:
        p.exit(1, 'Locale validation failed: ' + str(e) + '\n')
