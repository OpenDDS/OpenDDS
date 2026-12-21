.. news-prs: 5380

.. news-start-section: Fixes
- The ``==`` operator that ``opendds_idl`` generates for unions now returns true when both unions have the same discriminator and that discriminator selects no member.
  It previously returned false, so a union like that wasn't even equal to itself.
  This is a behavior change that applications comparing these unions might notice.
  It affects the FACE and Safety Profile mappings, and the C++11 and classic IDL-to-C++ mappings when :option:`opendds_idl -Gequality` is used.

.. news-end-section
