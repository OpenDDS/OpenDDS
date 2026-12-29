#!/usr/bin/env python3

'''\
Generates a table of contents index for an OMG spec PDF that the omgspec role
in links.py uses to link to sections in the spec. The PDF must be downloaded
manually from https://www.omg.org/spec/SLUG/VERSION/PDF. This requires PyMuPDF.
'''

import sys
import re
import json
import hashlib
import tempfile
import unittest
from pathlib import Path
from argparse import ArgumentParser

index_dir = Path(__file__).parent.parent / 'omg-specs'
section_number_re = re.compile(r'^(\d(\.\d+)*) (.*)')


def get_pdf_url(slug, version):
    return f'https://www.omg.org/spec/{slug}/{version}/PDF'


def get_index_path(slug, version, dir_path=index_dir):
    return Path(dir_path) / f'{slug}-{version}.json'


def read_pdf_toc(pdf_path):
    import pymupdf

    toc = []
    with pymupdf.open(pdf_path) as doc:
        # See https://pymupdf.readthedocs.io/en/latest/document.html#Document.get_toc
        for level, title, page, dest in doc.get_toc(simple=False):
            assert page >= 1
            kind = dest['kind']
            # PDFs have two kinds of internal links. One is named and the other
            # is page and coordinate based.
            # See https://pdfobject.com/pdf/pdf_open_parameters_acro8.pdf for URL syntax
            if kind == pymupdf.LINK_GOTO:
                loc = 'page={}&view=FitH,{}'.format(page, dest['to'].y)
            elif kind == pymupdf.LINK_NAMED:
                if 'name' in dest:
                    loc = dest['name']
                else:
                    loc = dest['nameddest']
            else:
                continue
            toc.append(dict(level=level, title=title, loc=loc))
    return toc


def write_index(index_path, slug, version, pdf_sha256, toc):
    # One TOC entry per line to keep diffs readable
    lines = ['{']
    for key, value in [('slug', slug), ('version', version),
            ('pdf_url', get_pdf_url(slug, version)), ('pdf_sha256', pdf_sha256)]:
        lines.append(f'  {json.dumps(key)}: {json.dumps(value)},')
    lines.append('  "toc": [')
    entries = [json.dumps(entry, ensure_ascii=False) for entry in toc]
    lines.append(',\n'.join('    ' + entry for entry in entries))
    lines += ['  ]', '}', '']
    Path(index_path).write_text('\n'.join(lines), encoding='utf-8')


def read_index(index_path):
    with Path(index_path).open(encoding='utf-8') as f:
        return json.load(f)


def build_sections(toc):
    '''Returns the nested sections and the sections by number and by title
    '''
    root = dict(subsections=[])
    sections_by_number = {}
    sections_by_title = {}
    section_stack = []
    last_section = root
    for entry in toc:
        level = entry['level']
        title = entry['title']

        # We only have level numbers, so we have to recreate the structure of
        # the sections by using last_section and section_stack to keep track
        # what the different levels mean.
        if level > len(section_stack):
            section_stack.append(last_section)
        elif level < len(section_stack):
            del section_stack[level - len(section_stack):]

        # Sections can be referenced by section number, which is preferred or
        # by part of or the whole title. See omgspec_role for why.
        section = dict(title=title, loc=entry['loc'], subsections=[], level=level)
        section_stack[-1]['subsections'].append(section)
        last_section = section
        m = section_number_re.match(title)
        if m:
            sections_by_number[m.group(1)] = section
        sections_by_title[title] = section
    return root['subsections'], sections_by_number, sections_by_title


class TestOmgSpecIndex(unittest.TestCase):
    toc = [
        dict(level=1, title='Preface', loc='page=3&view=FitH,700.0'),
        dict(level=1, title='1 Scope', loc='section.1'),
        dict(level=2, title='1.1 Sub “A”', loc='section.1.1'),
        dict(level=3, title='1.1.1 Sub Sub', loc='section.1.1.1'),
        dict(level=1, title='Annex B - Syntax', loc='annex.B'),
    ]

    def test_build_sections(self):
        sections, by_number, by_title = build_sections(self.toc)
        self.assertEqual([s['title'] for s in sections], ['Preface', '1 Scope', 'Annex B - Syntax'])
        sub = sections[1]['subsections'][0]
        self.assertEqual(sub['title'], '1.1 Sub “A”')
        self.assertEqual(sub['subsections'][0]['loc'], 'section.1.1.1')
        self.assertEqual(sections[2]['subsections'], [])
        self.assertEqual(list(by_number.keys()), ['1', '1.1', '1.1.1'])
        self.assertIs(by_number['1.1'], sub)
        self.assertEqual(len(by_title), len(self.toc))

    def test_round_trip(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = get_index_path('DDS', '1.4', tmp)
            write_index(path, 'DDS', '1.4', 'abc', self.toc)
            index = read_index(path)
        self.assertEqual(index['pdf_url'], 'https://www.omg.org/spec/DDS/1.4/PDF')
        self.assertEqual(index['pdf_sha256'], 'abc')
        self.assertEqual(index['toc'], self.toc)

    def test_committed_indexes(self):
        paths = list(index_dir.glob('*.json'))
        self.assertTrue(paths)
        for path in paths:
            index = read_index(path)
            self.assertEqual(path, get_index_path(index['slug'], index['version']))
            self.assertTrue(build_sections(index['toc'])[0])


if __name__ == '__main__':
    arg_parser = ArgumentParser(description=__doc__)
    arg_parser.add_argument('slug', help='OMG name of the spec in the URL, like DDS-XTypes')
    arg_parser.add_argument('version', help='Version of the spec in the URL, like 1.3')
    arg_parser.add_argument('pdf', type=Path, help='Path to the PDF')
    arg_parser.add_argument('--output-dir', metavar='PATH', type=Path, default=index_dir,
        help='Where to place the index. Default is %(default)s')
    args = arg_parser.parse_args()

    try:
        import pymupdf
    except ImportError:
        sys.exit('ERROR: PyMuPDF is required, install it using "pip install PyMuPDF"')

    toc = read_pdf_toc(args.pdf)
    if not toc:
        sys.exit(f'ERROR: {args.pdf} has no usable table of contents')
    pdf_sha256 = hashlib.sha256(args.pdf.read_bytes()).hexdigest()
    index_path = get_index_path(args.slug, args.version, args.output_dir)
    write_index(index_path, args.slug, args.version, pdf_sha256, toc)
    print(f'Wrote {len(toc)} sections to {index_path}')

# vim: expandtab:ts=4:sw=4
