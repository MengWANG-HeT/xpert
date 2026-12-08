Domain vocabulary and name bridging
===================================

The domain input/output vocabularies are the contract boundary of a domain
pack. The intended input and output vocabularies describe the union of fields
used by the engines. Concrete APIs do not necessarily expose the same fields
or per-field metadata; consult each API before integrating it.

Canonical names and aliases
---------------------------

The authoritative field identifier of a domain vocabulary is its
``canonical_name``. Each engine may use a different alias internally (for
example, the rule engine's ``wash_temperature_c`` vs the Bayesian engine's
``water_temperature_c``), bridged by ``FieldSpec``:

The following is a sketch, not a C++ declaration:

.. code-block:: text

   struct FieldSpec {
       Name canonical;    // authoritative identifier
       Name rule_alias;   // rule-engine alias
       Name bayes_alias;  // Bayesian-engine alias
       Name unit;         // authoritative unit (e.g. "g" / "kg" / "celsius" / "rpm")
       Name resolve(alias) -> canonical  // alias resolution; kNoName if no match
   };

``Vocabulary`` (``pack/vocabulary.hpp``) holds the input and output
``FieldSpec`` tables (fixed capacity ``kMaxVocabularyFields = 64``, zero heap)
and resolves any alias to its canonical name.

Unit normalisation
------------------

The same physical quantity may use different units across engines (weight:
grams in the rule engine, kilograms in the Bayesian engine). ``FieldSpec.unit``
declares the authoritative unit; each engine converts on its own side. The
vocabulary layer does no implicit conversion — conversion is an engine
responsibility.

Runtime registry and compile-time list
--------------------------------------

* **Runtime registry** (``core/registry.hpp``) — the in-domain declarations of
  vocabulary, attributes, engines, feedback, and injections; ``FieldRegistry``
  looks up by ``canonical`` or any alias. Adding an attribute appends data and
  never touches core.
* **Compile-time list** (``pack/domain_list.hpp``) — ``RulePackList`` and
  ``BayesPackList`` record *which* domains exist; adding a domain means adding
  an include and one list entry, without changing core. ``pack/registry.hpp``
  is only the mechanism those lists are built from: a ``TypeList`` template and
  the ``for_each_type`` walk over it.

The domain-pack contract
------------------------

``pack/pack.hpp`` expresses two kinds of pack contract with the detection
idiom:

* ``RulePack`` **five pieces** — ``Vocabulary`` / ``Derivation`` / ``Policy`` /
  ``ThresholdRoles`` / ``Messages``.
* ``BayesPack`` **schema** — ``attributes`` / ``condition_schema`` /
  ``support`` / ``gate`` / ``constraints`` / ``topology_order`` / ``shared``.

Both pack shapes can declare ``manifest()`` (a ``PackManifest``). A detected
pack shape alone does not establish that it has a runnable inference path.
