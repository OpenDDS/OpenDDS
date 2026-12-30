.. news-prs: 5425

.. news-start-section: Fixes
- A ``DynamicData`` sample that doesn't have an ``@optional`` member used in a content filter or query condition now doesn't match it, the same as with generated type support.
  A filter that uses a field name that doesn't exist doesn't match new samples either, and logs a warning the first time.
  Before, such a field was compared as if it was 0.
  With transports other than RTPS/UDP, a late-joining reader with such a filter can now get all stored samples, the same as with generated type support.

.. news-end-section
