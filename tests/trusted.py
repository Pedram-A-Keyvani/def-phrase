#!/usr/bin/env python3
"""trusted.py [DIR]: try the lines that proofs take on trust.

What a word written in C needs and says of itself under `Proofs:` is proven by nobody, and every proof rests on it. So
each such line in the library DIR (def-phrase-lib, beside def-phrase, when left out) is asked here of odd values: those
where whole numbers and fractions meet, and where either runs out. A line of a word with lines under it (`for each`) holds
in those lines: it is counted, and not asked.
"""
import os, re, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
library = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..', '..', 'def-phrase-lib'))
ODD = '0, -1, 1, 2, 3, 0.1, 0.3, -0.5, TINY, 9007199254740992, 9007199254740993, 9007199254740992.5, -9007199254740993, 9223372036854775807'.replace('TINY', '0.' + '0' * 200 + '1')
FEW = '-2, 0, 1, 3'
# what is said of a word that is no question: a flag, as the library writes it (`ⁿ is N` has a sign, not a word)
flags = [re.escape(said).replace('SIGN', r'\W+') for said in re.findall(r'^statement (.*)$', open(os.path.join(library, 'grammar', 'flags.def'), encoding='utf-8').read(), re.M)]
FLAG = re.compile('|'.join(re.sub(r'\b[A-Z]{2,}\b', '.+', said) for said in flags))


def bare(sentence):
    """a sentence as it reads inside another: without its dot, and its capital"""
    sentence = sentence.strip().removesuffix('.')
    return sentence[0].lower() + sentence[1:] if re.match('[A-Z][a-z]', sentence) else sentence


def words(path):
    """(header, needs, proofs) of each word in C that says something of itself"""
    header, part = None, None
    for line in open(path, encoding='utf-8').read().split('\n') + ['end']:
        if line and not line.startswith(' '):
            if header and proofs:
                yield header, needs, proofs
            header = line[len('machine '):] if line.startswith('machine ') else None
            needs, proofs = [], []
            part = needs
        elif line == '    Proofs:':
            part = proofs
        elif re.match(r' {4}\S', line) and part is not proofs:
            part = None # the C, after what is said of the word
        elif part is not None and line.strip() and not FLAG.fullmatch(bare(line)):
            part.append(bare(line))


def asked(phrase, needs, line, number):
    """the lines that ask LINE of every odd value, and what is said when it does not hold"""
    claim, _, when = line.partition(' when ')
    claim, when = (part.replace('the result', f'({phrase})') for part in (claim, when))
    names = sorted(set(re.findall(r'\b[A-Z]+\b', ' '.join([claim, when] + needs))))
    out, depth = [], 0
    def add(text):
        out.append('    ' * depth + text + ('' if text.endswith('?') else ':' if text.startswith('for each') else '.'))
    for name in names:
        add(f'for each {name.lower()} in {"lists" if name == "ITEMS" else "tables" if name in ("THING", "TABLE") else "names" if name == "KEY" else "anything" if " is a " in line else "truths" if name == "QUESTION" else "few" if " is one of " in line else "odd"}')
        depth += 1
    small = lambda text: re.sub(r'\b[A-Z]+\b', lambda m: m[0].lower(), text)
    for question in needs + ([when] if when else []):
        add(f'so is ({small(question)})')
        add('it did not work?') # the word gives nothing here, so nothing is said of what it gives
        out.append('    ' * (depth + 1) + 'so is 0 > 1.')
        add('so?')
        depth += 1
    add(f'held is ({small(claim)})')
    add('it did not work?') # it gave nothing, and said why: that breaks no promise
    out.append('    ' * (depth + 1) + 'held is 1 > 0.')
    add('not held?')
    out.append('    ' * (depth + 1) + f'say "not so: line {number}".')
    return out


lines, unasked, wrong, failed = [], 0, set(), []
with tempfile.TemporaryDirectory() as home:
    # they run inside a copy of the library: they may say what only the library sees
    copy = os.path.join(home, 'library')
    shutil.copytree(library, copy, ignore=shutil.ignore_patterns('.git'))
    chapters = sorted({os.path.relpath(folder, copy).replace(os.sep, '/') for folder, _, files in os.walk(copy) if folder != copy and not folder.startswith(os.path.join(copy, 'tests')) and any(f.endswith('.def') for f in files)})
    programs = []
    for chapter in chapters:
        program = [f'odd is [{ODD}]', f'few is [{FEW}]', 'lists is ["", "ab", [], [1, 2]]', 'truths is [1 > 0, 0 > 1]',
                   'one is a new table', 'put 1 in one at "a"', 'tables is [one, a new table]', 'names is ["a", "b"]', 'anything is [one, "ab", "", [], [1], 0]']
        before = len(lines)
        for file in sorted(f for f in os.listdir(os.path.join(copy, chapter)) if f.endswith('.def')):
            for phrase, needs, proofs in words(os.path.join(copy, chapter, file)):
                for line in proofs:
                    if phrase.startswith(('for each', 'repeat', 'STEP until')):
                        unasked += 1
                        continue
                    lines.append((phrase, line))
                    program += asked(phrase, needs, line, len(lines) - 1)
        if len(lines) > before:
            path = os.path.join(copy, f'odd-{chapter}', 'odd.def')
            os.mkdir(os.path.dirname(path))
            with open(path, 'w', encoding='utf-8') as f:
                f.write('\n'.join(l if l[-1] in '.:?' else l + '.' for l in program) + '\n\nresources\n' + ''.join(f'    {c}\n' for c in chapters))
            programs.append(subprocess.Popen([os.path.join(here, '..', 'def-phrase'), 'run', path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding='utf-8'))
    for program in programs:
        said, error = program.communicate()
        wrong |= {int(n) for n in re.findall(r'not so: line (\d+)', said)}
        if program.returncode:
            failed.append(error)
if not lines:
    sys.exit(f'{library}: no word in C says anything of itself')
for n in sorted(wrong):
    print(f'not always so: `{lines[n][1]}`, of `{lines[n][0]}`')
print(*failed, sep='\n', end='')
print(f'{len(lines)} trusted lines, {len(wrong)} wrong ({unasked} more hold only in the lines under their word)')
sys.exit(bool(wrong or failed))
