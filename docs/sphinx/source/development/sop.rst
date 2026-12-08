Changing documentation without breaking the build
=================================================

This page answers one question: in what order does a documentation change have to be made
so the gates that judge it stay green? It does not claim a script enforces the order, or
that following it makes a change correct rather than checkable.

The order that works
--------------------

1. **Freeze the English text.** One H1, no unfilled placeholder, no date, no internal
   number. English is canonical; a translation is an event, not a parallel draft.
2. **If the page moves or is renamed, move everything with it.** The page, its catalog,
   the toctree entry and every cross-reference belong in one change. A toctree that still
   names the old path builds with a warning, and the translation gate looks the catalog
   up by its source path.
3. **If code moved, re-point the citations.** A new file block shifts every line below
   it, so a ``path:line`` that was right yesterday may now point into another function.
   Run the citation gate before committing.
4. **If an example changed, regenerate what it produces.** Transcript, CSV and figure are
   derived from the program; regenerate in that order, then re-pin.
5. **If a pack, domain or claim changed, regenerate its mirror.** Both are generated, and
   a page that states the old count is drift.
6. **Translate last.** Run the translation update, translate the new entries, clear every
   fuzzy marker you have actually translated, compile the catalogs, and commit the source
   text and the catalogs together.
7. **Run the document gates on the staged tree, then commit.** If the change is meant to
   be built, the push must carry the emoji the Docs job looks for.

What breaks after what
----------------------

.. list-table::
   :header-rows: 1
   :widths: 34 38 28

   * - Change
     - Regenerate or re-check
     - Gate
   * - a line moves in a cited file
     - every ``path:line`` that points into it
     - ``citation_gate.py:4``
   * - English text on a page changes
     - the catalog entry, its translation, the compiled catalog
     - ``docsurface_gate.py:17``, ``docsurface_gate.py:550``
   * - a section title changes
     - a new catalog entry for the title
     - ``docsurface_gate.py:86``
   * - a page moves
     - the catalog path and every reference to the old path
     - ``docsurface_gate.py:566``
   * - a pack manifest changes
     - the compliance mirror and its provenance
     - ``docsurface_gate.py:11``
   * - an example program changes
     - its transcript, its CSV, its figure, the figure pins
     - ``docsexamples_gate.py:51``, ``docsexamples_gate.py:43``
   * - an include is added to a page
     - a tracked file with language, line numbers and a caption
     - ``docsexamples_gate.py:35``
   * - a template-owned file changes
     - a declared fork with a patch and an exit condition
     - ``scaffold_gate.py:9``

The translation event
---------------------

The documentation build runs ``make gettext`` and ``sphinx-intl update`` and then renders
HTML (``docs/build.py:538``, ``docs/build.py:548``). It never compiles a catalog: there is
no ``msgfmt`` or equivalent in that file. The tracked helper that compiles one is
``.github/project/docs/po2mo.py`` (``po2mo.py:2``), and it has to be run by hand for every
catalog that changed.

.. code-block:: bash

   python3 .github/project/docs/po2mo.py docs/sphinx/locales/zh_CN/LC_MESSAGES/development/sop.po

Two rules make this sharper than it looks. The update marks a changed entry fuzzy; the
gate refuses a fuzzy entry outside the header (``docsurface_gate.py:17``), and the
compiler skips fuzzy entries, so an untranslated fuzzy entry silently keeps the English
sentence. A catalog with no translated entry at all is a failure, not a placeholder
(``docsurface_gate.py:46``).

What the contributor guide does not say
---------------------------------------

The local loop ``.github/CONTRIBUTING.md`` documents is C and C++ work: format, tidy,
MegaLinter, one build. That linter is scoped to C and C++, 44 files and none of the gate
scripts (``python_gate.py:7``). The installed hook is narrower still — formatting, the
include guard, a scaffold check and the commit message — and no document gate is a hook.
A contributor can follow the guide, see green, and never run a document gate.

``README.md`` repeats the mismatch: it says three platforms build and run CI legs, while
the matrix has three build legs (``ci-build-test.yml:29``) and two test legs
(``full-test-automation.yml:39``), and the build leg switches the suite off
(``ci-build-test.yml:77``). A green Windows build is a compile result.

The Docs job is the sharper case. It starts only when the controller sees the
documentation emoji (``metadata-controller.yml:214``), and the orchestrator gates the
job on that output (``ci-orchestrator.yml:331``). The scope declaration calls this
starvation (``scope_gate.py:16``): a change that breaks the build can land on a push
without the emoji and stay green until somebody pushes one.

What this page does not claim
-----------------------------

This page does not claim that the order above is enforced anywhere, that a local run
reproduces the CI image, or that a translated page is complete because it builds.
