#!/usr/bin/env python3
"""KERNEL.md says what the compiler does: its words, the facts it knows, and what each example prints."""
import concurrent.futures
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
page = (ROOT / 'KERNEL.md').read_text(encoding='utf-8')
source = (ROOT / 'src/words.c').read_text(encoding='utf-8')
wrong = []


def differ(what, said, known):
    wrong.extend(f'{what} `{name}` is in KERNEL.md, and not in src/words.c' for name in sorted(said - known))
    wrong.extend(f'{what} `{name}` is in src/words.c, and not in KERNEL.md' for name in sorted(known - said))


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



def run(example):
    """What is wrong with an example, or None: it is run, and what it prints is what the page says under it."""
    number, block, after = example
    program = folder / f'example{number}.def'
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
        return f'this example of KERNEL.md gives\n{gives}\nand not\n{says}\n' + re.sub('^', '    ', block.rstrip(), flags=re.M)


examples = [(at.start(), at[1], page[at.end():].lstrip()) for at in re.finditer(r'^```\n(.*?)^```$', page, re.S | re.M)
            if re.search(r'\n\nresources$', at[1], re.M)]
with tempfile.TemporaryDirectory(dir=ROOT / 'tests/programs') as made, concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    folder = pathlib.Path(made)
    wrong.extend(filter(None, pool.map(run, examples)))

print('\n'.join(wrong + [f'{len(rows)} facts and {len(examples)} examples of KERNEL.md, {len(wrong)} wrong']))
sys.exit(bool(wrong))
