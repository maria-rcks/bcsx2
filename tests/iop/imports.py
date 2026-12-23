"""Writes the import tables of a module: for every function that its source calls, the number that ps2sdk's headers give it.
usage: imports.py SOURCE.c > TABLES.c"""
import os, re, sys

source = open(sys.argv[1]).read()
called = set(re.findall(r'\b(\w+)\(', source)) | {'printf'}
folder = os.environ['PS2SDK'] + '/iop/include/'
# These have the same library in another version, with other numbers. A module says so by including them.
twice = {'xmcman.h', 'xsio2man.h', 'rsio2man.h', 'xmodload.h', 'xthbase.h'}
included = re.findall(r'#include <(\w+\.h)>', source)
tables, seen = {}, set()
for name in included + sorted(set(os.listdir(folder)) - set(included) - twice):
    if not os.path.isfile(folder + name): continue
    text = open(folder + name, errors='replace').read()
    table = re.search(r'DECLARE_IMPORT_TABLE\((\w+), *(\d+), *(\d+)\)', text)
    if not table: continue
    for number, function in re.findall(r'DECLARE_IMPORT\((\d+), *(\w+)\)', text):
        if function in called - seen:
            seen.add(function)
            tables.setdefault(table[1], [table[2], table[3], {}])[2][int(number)] = function
for name in dict.fromkeys(['irx.h'] + included): print(f'#include <{name}>')
for library, (major, minor, functions) in tables.items():
    print(f'DECLARE_IMPORT_TABLE({library}, {major}, {minor})')
    for number in sorted(functions): print(f'DECLARE_IMPORT({number}, {functions[number]})')
    print('END_IMPORT_TABLE')
