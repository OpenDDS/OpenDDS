.. news-prs: 0

.. news-start-section: Fixes
- With the IDL-to-C++11 mapping, a sample that doesn't have an ``@optional`` member used in a content filter, query condition, or multitopic expression now doesn't match it.
  Before, the evaluation threw an exception: ``write``, ``read_w_condition``, ``take_w_condition``, and ``get_trigger_value`` threw it to the application, and a data reader receiving the sample terminated the process.
  The sample doesn't match even when the member is only used in one side of an ``OR``, as in ``a = 3 OR b = 20``, or under ``NOT``.
- A content filter or query condition that can't be evaluated on a sample, like one that uses a field name that doesn't exist, now doesn't match it instead of throwing, and logs a warning the first time.

.. news-end-section
