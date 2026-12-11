.. news-prs: 5372

.. news-start-section: Fixes
- For sequences of arrays in types generated with :option:`opendds_idl -Lspcpp` (Safety Profile C++ mapping), ``==`` and ``!=`` now compare array elements instead of array addresses.
  Previously two distinct non-empty sequences of arrays never compared equal.
- Sequences of strings in the same mapping now compare string contents instead of string addresses.

.. news-end-section
