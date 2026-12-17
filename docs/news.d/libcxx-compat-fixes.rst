.. news-prs: 5316

.. news-start-section: Fixes
- Fixed ``DynamicType`` member lookups by name failing when built with libc++.
  libc++ looked up map keys with ``std::less<>``, which compared ``TAO::String_Manager`` member names by pointer instead of using TAO's ``std::less`` specialization.
.. news-end-section
