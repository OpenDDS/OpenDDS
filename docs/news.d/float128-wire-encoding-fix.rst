.. news-prs: 5311 5375

.. news-start-section: Fixes
- Fixed ``long double`` (float128) values being sent as native x87 80-bit bytes instead of IEEE 754 binary128 on platforms such as x86-64 Linux and Intel macOS.
  The JSON hex representation of float128 values in ``DynamicData`` is now little-endian binary128 on all platforms, matching the dds-xtypes test data.
  ``DynamicData`` now keeps the full binary128 precision of float128 values set from JSON or read from samples, even where ``long double`` has less precision.

  - *Backwards Compatibility Note*: On those platforms, ``long double`` values exchanged with older OpenDDS versions will be misread.

.. news-end-section
