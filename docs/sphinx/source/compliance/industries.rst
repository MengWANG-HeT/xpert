By industry
===========

Eight industries, eight cards, the same six questions in the same order: what
the customer asks, what they actually read, what can be given today, what is
missing, what may be said, and what may not. The order is the order the
questions arrive in, which is why the answer to "can you do my industry" is on
the fifth line and not the first.

The standard numbers below carry the edition that was checked. Where an edition
is named, it is the current one at the time of writing.

Appliance — IEC 60730-1:2022 Annex H / IEC 60335-1
--------------------------------------------------

**Asked:** "Which Class B self-tests are implemented?"

**They read:** the Annex H self-test list, the periodic call site, and where the
temperature / weight limits are enforced.

**Today:** the recommender declares Class A; the limits are suggestions and are
enforced in a control layer; E1/E2 evidence covers the rules and thresholds.

**Missing:** Class B self-tests, hardware evidence, and independent V&V.

**May say:** "the recommender is a Class A software item; temperature and weight
limits must be enforced in the control layer, and this library supplies the
recommendation and the trace."

**May not say:** "supports Class B", "meets IEC 60730".

Industrial — IEC 61508-3:2010
-----------------------------

**Asked:** "Which SIL, and how is the technique table filled in?"

**They read:** the HR / R / NR ratings in the technique tables, and structural
coverage evidence.

**Today:** a per-decision coverage gate and a mutation baseline exist (the
rule-base V&V checker and mutation driver).

**Missing:** the row-by-row mapping from the technique tables to this
repository's gates.

**May say:** "organised by the IEC 61508-3 technique tables (no SIL claimed);
coverage and mutation evidence are provided."

**May not say:** any SIL 1–3; "conforms to IEC 61508".

Automotive — ISO 26262
----------------------

**Asked:** "Do you conform to ISO 26262, and at which ASIL?"

**They read:** the SEooC delivery package, the safety-requirement trace, and the
failure analysis.

**Today:** the delivery follows the SEooC *shape* (assumed context plus an
explicit boundary declaration).

**Missing:** an independent failure analysis and the ASIL-decomposition mapping.

**May say:** "delivered in SEooC shape (no ASIL claimed)."

**May not say:** "conforms to ISO 26262"; any ASIL.

Machinery — ISO 13849-1:2023
----------------------------

**Asked:** "Can you reach PL d?"

**They read:** the architecture category, MTTFd, diagnostic coverage,
common-cause failure, and the calculation that combines them.

**Today:** nothing, and that is the answer. This library has no gate authority,
no safety input and no two-channel architecture, so every input the
performance-level argument needs lives with somebody else.

**Missing:** nothing. A PL argument for the machine is the integrator's safety
function.

**May say:** "the safety function of the machine belongs to the integrator;
this library supplies its own evidence and takes no part in the PL calculation."

**May not say:** "reaches PL …", "participates in the PL calculation".

Medical — IEC 62304:2006+A1:2015
--------------------------------

**Asked:** "Which software safety class, and is this a medical device?"

**They read:** the software safety class, the risk classification, and the
documentation trace.

**Today:** no class is declared; the triage example is explicitly labelled as
non-medical.

**Missing:** risk classification and medical-grade documentation traceability.

**May say:** "not a medical device; the triage example is explicitly
non-medical."

**May not say:** "a medical device", "meets IEC 62304 class …".

Railway — EN 50716:2023
-----------------------

**Asked:** "Is this SIL-approved for railway?"

**They read:** independence evidence and a safety case.

**Today:** reproducibility only — same input gives the same output, and every
gate is re-runnable.

**Missing:** an independence assessment and a railway safety case.

**May say:** "provides reproducible evidence (no independence claimed)."

**May not say:** "SIL-approved for railway", "a railway safety case".

Aviation — DO-178C
------------------

**Asked:** "Do you target DO-178C?"

**They read:** the DO-178C objectives, MC/DC structural coverage, and lifecycle
data.

**Today:** not pursued, and stated as such; the MC/DC *idea* is borrowed for
rule mutation testing without claiming certification.

**Missing:** everything — this is an explicit non-goal.

**May say:** "borrows the MC/DC idea for rule mutation testing; does not claim
DO-178C."

**May not say:** "DO-178C certification", any DAL level.

AI governance — NIST AI RMF 1.0 / ISO/IEC 42001 / EU AI Act / ISO/IEC 25059
---------------------------------------------------------------------------

**Asked:** "Is this AI, and how do you guarantee transparency and that it can be
switched off?"

**They read:** whether it learns, what it learns, where data goes, whether it can
be switched off, and whether it can explain itself.

**Today:** deterministic by default; the Bayesian engine updates preference rows
only, is off / rollback-able / exportable, and ``DecisionRecord`` is explainable.

**Missing:** field data governance and the user-notification flow (outside this
repository).

**May say:** "a deterministic rule engine; optional preference thresholds update
in a bounded way on user feedback, and can be switched off."

**May not say:** "AI-driven", "automatically learns user habits".
