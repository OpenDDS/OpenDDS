.. news-prs: 5421

.. news-start-section: Fixes
- For unions generated with :option:`opendds_idl -Lface` (FACE C++ mapping) or :option:`opendds_idl -Lspcpp` (Safety Profile C++ mapping), ``==`` and ``!=`` now compare array members element by element.
  Previously two unions with an array selected never compared equal.
  With ``-Lspcpp``, arrays that contain strings directly or in struct members still compare unequal (:ghissue:`5398`).
- In unions generated for the same mappings, comparing string members no longer crashes when a string is null.

.. news-end-section
