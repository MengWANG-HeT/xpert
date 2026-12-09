from pathlib import Path
from datetime import datetime
import numpy as np
import sys
import os
import json
sep = os.path.sep
sys.path.insert(0, os.path.abspath('..'))
sys.path.insert(0, os.path.abspath(os.path.dirname(__file__)))  # make `_ext` importable
_get_root_path_list = (lambda : (Path(__file__).__str__()).split(sep)[:-4])
lang_tag_map = {
    'en': 'en',
    'zh': 'zh_CN',
    'jp': 'ja'
}


def _get_root_path() -> str:
    return sep.join(_get_root_path_list())


def _inherit_root_metadata():
    with open(_get_root_path() + sep + 'metadata.json', 'r', encoding='utf-8') as f:
        _meta = json.load(f)
    return _meta


def _allocate_doc_version(x: str, vers: list[str]):
    _x = np.array([int(_) for _ in x.split('.')])
    _vers = [[a := _.split('.'),
              a.extend(['0' for i in range(3-len(a))]) if len(a) < 3 else a[:3] if len(a) > 3 else a,
              a][-1] for _ in vers]
    _vers = np.array([[int(j) for j in i] for i in _vers])
    options, _distance = [all((_x - _ >= 0)) for _ in _vers], []
    for v1, v2 in zip(_vers, options):
        if not v2:
            _distance.append(3000)  # max distance
        else:
            _distance.append(np.dot(np.abs(_x - v1), np.array([10, 1, 0.1])))  # weight for majors, minors, patches
    return vers[np.argmin(_distance)]


_metadata = _inherit_root_metadata()
project = _metadata.get('name')
copyright = f"{datetime.now().year}, {_metadata.get('team')}"
author = ', '.join([_.split(' <')[0] for _ in _metadata.get('authors')])
release = _metadata.get('version')
version = _allocate_doc_version(release, _metadata.get('doc_versions'))


numfig = True
numfig_format = {'figure': 'Figure %s', 'code-block': 'Code %s'}

# MathJax is the only thing this site fetches while a reader reads it; every other page is
# self-contained. Sphinx's default is `mathjax@3` -- a floating major, so a 3.x release could
# change how a formula renders with nothing in this repository changing. Pinned exactly, for
# the reason D12 pins docutils: a rendering rule calibrated on one version is a claim about
# that version. `site_gate` S7 keeps it pinned and keeps the equations on the page.
mathjax_path = 'https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-mml-chtml.js'

extensions = [
    'sphinx.ext.autodoc',
    'sphinx.ext.viewcode',
    'sphinx.ext.todo',
    'sphinx.ext.intersphinx',
    '_ext.compliance',
]
templates_path = ['_templates']
exclude_patterns = [
    '_build', 'Thumbs.db', '.DS_Store',
    # A template is not a page. `examples/_domain_template.rst` carries `<domain>` and
    # `<Title>` placeholders for authors to fill in, so rendering it asks the compliance
    # extension for a pack literal called "<domain>" and raises MissingMirror -- the docs
    # build has been failing on exactly that since the extension stopped degrading to a
    # notice (30b9773), and nobody saw it because the docs job only runs on a `:book:`
    # push (I30). `docsurface_gate` D8 now requires any page with an unfilled placeholder
    # to appear here, so the template cannot silently become buildable again.
    'examples/_domain_template.rst',
]

# internationalization configuration
languages = [lang_tag_map.get(_) for _ in _metadata.get('doc_languages')]
language = 'en'  # default language (English is canonical; Chinese is a faithful translation)
locale_dirs = ['../locales/']  # translation scripts
gettext_compact = False
gettext_uuid = True


# multi-versions
html_context = {
    'current_version': version,
    'versions': [ ('latest', '/latest/')] + [(f'{_}', f'/{_}/') for _ in _metadata.get('doc_versions')],
}

# html output
html_theme = 'sphinx_rtd_theme'  # use rtd theme
html_static_path = ['_static']
html_logo = '../images/ALL_xpert_logo.svg'
html_favicon = '../images/ALL_xpert_logo.svg'
html_css_files = [
    'custom.css',
]
# After the theme's own script tags, so `SphinxRtdTheme` exists when it runs; it replaces the
# theme's menu-scroll handlers rather than adding to them -- see the file for why.
html_js_files = [
    'sidebar.js',
]
