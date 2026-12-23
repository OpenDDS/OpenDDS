.. news-prs: 5303

.. news-start-section: Fixes
- C++11 generated unions now throw ``CORBA::BAD_PARAM`` when ``_d()`` would
  select a different member, or when code accesses an inactive member.
  Alternative discriminator values that select the active member remain valid.
.. news-end-section
