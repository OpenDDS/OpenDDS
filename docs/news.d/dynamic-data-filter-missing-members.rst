.. news-prs: 5425

.. news-start-section: Fixes
- A ``DynamicData`` sample that doesn't have an ``@optional`` member used in a content filter or query condition now doesn't match it, the same as with generated type support.
  A filter that uses a field name that doesn't exist doesn't match either, and logs a warning the first time.
  Before, such a field was compared as if it was 0.
- If a content filter uses a field that the writer's type doesn't have, the writer now leaves the filtering to the reader.
  Before, a writer with generated type support didn't send new samples to such a reader.
  While such a reader is matched, all readers of the writer filter for themselves.
  With transports other than RTPS/UDP, a durable reader with such a filter that joins late can now get stored samples from a ``DynamicData`` writer unfiltered, the same as with generated type support.

.. news-end-section
