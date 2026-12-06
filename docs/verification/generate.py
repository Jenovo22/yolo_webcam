#!/usr/bin/env python3
"""Render the offline verification presentation from the audited evidence JSON.

Editing data.json changes claims; rerun the referenced checks before updating
results. Generating HTML never executes tests or marks a requirement complete.
"""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent

def main():
    payload = (HERE / 'data.json').read_text()
    json.loads(payload)
    template = (HERE / 'template.html').read_text()
    (HERE / 'index.html').write_text(template.replace('__MATRIX_DATA__', payload.replace('</', '<\\/')))

if __name__ == '__main__':
    main()
