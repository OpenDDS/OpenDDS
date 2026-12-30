.. news-prs: 5372

.. news-start-section: Fixes
- For sequences of arrays in types generated with :option:`opendds_idl -Lspcpp` (Safety Profile C++ mapping), ``==`` and ``!=`` now compare array elements instead of array addresses.
  Previously two distinct non-empty sequences of arrays never compared equal.
- Sequences of strings in the same mapping now compare string contents instead of string addresses.
- For sequences of strings in types generated with :option:`opendds_idl -Lface` (FACE C++ mapping), ``==`` and ``!=`` no longer crash when an element is null.
  Sequences of arrays with a dimension of about 900 or more elements in this mapping now compile when ``==`` or ``!=`` is used.

.. news-end-section
