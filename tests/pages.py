#!/usr/bin/env python3
"""KERNEL.md says what the compiler does: its words, the facts it knows, and what each example prints. `pages.py PAGE ...` runs the
examples of other pages instead, as a library's, with the packages of the `tests/programs` that is nearest over each."""
import concurrent.futures
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
wrong = []


def kernel_page():
    """Whether the page and the compiler have the same words, of src/load/entries.c, and facts, of src/load/facts.c."""
    page = (ROOT / 'KERNEL.md').read_text(encoding='utf-8')
    source = ''.join((ROOT / 'src/load' / name).read_text(encoding='utf-8') for name in ('entries.c', 'facts.c'))

    def differ(what, said, known):
        wrong.extend(f'{what} `{name}` is in KERNEL.md, and not in src/load' for name in sorted(said - known))
        wrong.extend(f'{what} `{name}` is in src/load, and not in KERNEL.md' for name in sorted(known - said))

    words = page.split('\n## The four words\n')[1].split('\n## ')[0]
    declares = re.search(r'kinds\[\] = \{(.*?)\};', source)[1]
    differ('the word', set(re.findall(r'^\| `(\w+)` \|', words, re.M)), {'resources', *re.findall(r'"(\w+)"', declares)})

    table = re.search(r'word_facts\[\] = \{(.*?)\n\};', source, re.S)[1]
    facts = {*re.findall(r'strcmp\((?:fact|field), "([a-z ]+)"\)', source), *re.findall(r'\{"([a-z ]+)"', table)} - {'definition'}
    FACT = r'`(?:WORD|LINE)\["([a-z ]+)"\]`'
    rows = {name for row in re.findall(r'^\| \[`(?:WORD|LINE)\[.*', page, re.M) for name in re.findall(FACT, row.split('|')[1])}
    heads = {name for head in re.findall(r'^#### .*', page, re.M) for name in re.findall(FACT, head)} | {'lines', 'instead'}  # they have parts of their own
    differ('the fact', rows, facts)
    differ('the part on the fact', heads, facts)
    print(f'{len(rows)} facts of KERNEL.md')


def run(example):
    """What is wrong with an example, or None: it is run, and what it prints is what the page says under it."""
    name, folder, number, block, after = example
    program = folder / f'{name[:-3].lower()}{number}.def'
    program.write_text(block, encoding='utf-8')
    ran = subprocess.run([ROOT / 'def-phrase', 'run', program], capture_output=True, encoding='utf-8')
    gives = (ran.stdout + ran.stderr).strip()
    if after.startswith('Output: `'):  # `5`, then `6`. What is after the last one is not output
        says = '\n'.join(re.findall(r'`([^`]*)`', re.match(r'Output: (?:(?:, then |, )?`[^`]*`)+', after)[0]))
    else:
        says = re.match(r'(?:Output|The compiler stops with):\n\n```\n(.*?)\n```', after, re.S)
        says = says[1] if says else 'nothing: there is no `Output:` under it'
    line = re.compile(r'^\S*\.def, line')  # the file's name is the test's
    if line.sub('', gives) != line.sub('', says):
        return f'this example of {name} gives\n{gives}\nand not\n{says}\n' + re.sub('^', '    ', block.rstrip(), flags=re.M)


def programs_of(path):
    """The folder whose package.txt says what the page's examples may use."""
    return next(over / 'tests/programs' for over in path.parents if (over / 'tests/programs/package.txt').exists())


if len(sys.argv) == 1:
    kernel_page()
pages = [pathlib.Path(path).resolve() for path in sys.argv[1:]] or [ROOT / 'KERNEL.md']
folders = {path: tempfile.TemporaryDirectory(dir=programs_of(path)) for path in pages}
examples = []
for path in pages:
    text = path.read_text(encoding='utf-8')
    examples += [(path.name, pathlib.Path(folders[path].name), at.start(), at[1], text[at.end():].lstrip())
                 for at in re.finditer(r'^```\n(.*?)^```$', text, re.S | re.M) if re.search(r'\n\nresources$', at[1], re.M)]
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    wrong.extend(filter(None, pool.map(run, examples)))
for folder in folders.values():
    folder.cleanup()

print('\n'.join(wrong + [f'{len(examples)} examples of {", ".join(path.name for path in pages)}, {len(wrong)} wrong']))
sys.exit(bool(wrong))
