Reference
=========

This section is the **contract**: one page per group, grouped by the work you
are doing rather than by the file that declares it. It tells you what you can
call, what comes back, and what happens when a call refuses.

What is promised here, and what is not
--------------------------------------

Every public unit in this library belongs to exactly one group, and each group
is documented at the level a caller needs: the entry points you call, the shape
of the data they exchange, and the way a call says no.

It deliberately does not expand the declarations one by one. A per-declaration
listing tells you what exists without telling you what to do with it; the symbol
pages carry that detail, and this section does not duplicate it.

Two consequences, stated plainly
--------------------------------

- **A missing entry point means missing documentation.** If you need something
  this section does not mention, the honest reading is that the documentation
  owes you a page, not that the library lacks the seam.
- **Names are stable, ordering is not.** The names on these pages are the
  contract; the order in which items are listed under a name is not, and no
  page promises otherwise.

The seven groups
----------------

.. list-table::
   :header-rows: 1
   :widths: 20 44 36

   * - Group
     - What is in it
     - Read it when
   * - :doc:`core`
     - the values both engines exchange, and the check a pack has to pass
     - you write a pack, or you read a decision
   * - ``rule``
     - the deterministic engine over a pack and its thresholds
     - a rule pack decides and you need the audit record
   * - ``bayes``
     - the adaptive engine over a model: inference, update, state export
     - an observation becomes a distribution, or feedback moves it
   * - ``pack``
     - what a pack declares, and what a caller may ask about one
     - you add a domain, or you look one up by id
   * - ``platform``
     - the port's clock and sleep, and a library-side pacing shaper
     - you port the library to a host or a board
   * - ``api``
     - the frozen C surface, and the module that binds it
     - you call the library from outside C++
   * - ``examples``
     - the worked domains shipped with the library
     - you want a model to imitate rather than a theory

Only the core page is published today; the other six follow its shape.

Three faces, one implementation
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 14 36 50

   * - Face
     - Entry point
     - What it is for
   * - C++17
     - the expert-system interface, the rule-engine template, the Bayesian functions
     - header-only use of the whole library
   * - C11
     - the rule and Bayesian functions behind the ``xpert_`` prefix, the pack manifest query, the version and error strings
     - linking from C, or from another language through C
   * - Python
     - the ``xpert_python`` module
     - scripted runs and batch experiments

They are not three implementations. The Python module calls the C surface.

How to find something
---------------------

.. list-table::
   :header-rows: 1
   :widths: 22 32 46

   * - You know
     - Go to
     - Because
   * - the task
     - :doc:`../getting-started`
     - the step-by-step page for a first build and a first decision
   * - a name
     - the group page that owns it
     - its entry-point table lists the call, its input, its return and its refusal
   * - a word
     - :doc:`../framework/glossary`
     - defined once, in the language of this library
   * - an area
     - the group table above
     - one page per area, entry points first

Two routes have no page yet: there is no task index beyond the getting-started
page, and there is no separate symbol index, so a name is looked up on the
group page that owns it.

Naming rules, and what this section will not do
-----------------------------------------------

.. list-table::
   :header-rows: 1
   :widths: 26 74

   * - Name
     - What it means
   * - ``RuleEngine<RulePack>``
     - the engine template applied to one pack; the pack does not implement the interface itself
   * - ``xpert_*``
     - the C ABI; every function that can fail returns ``xpert_err_t``
   * - ``XPERT_ERR_*``
     - the error code the caller branches on, one code per cause
   * - ``origin`` / ``certainty``
     - orthogonal: where a value came from, and how much to trust it
   * - ``m0_alpha``
     - the frozen prior that a missing observation falls back to

This section will not replace the task pages, will not list internals such as
detail headers or file layout, and will not promise execution cost or accuracy.
