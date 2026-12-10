.. news-prs: 5369

.. news-start-section: Fixes
- Fixed a crash when ``Cached_Allocator_With_Overflow`` couldn't allocate its pool, for example when the safety profile memory pool is exhausted.
  It now logs a warning and allocates from the heap instead.

.. news-end-section
