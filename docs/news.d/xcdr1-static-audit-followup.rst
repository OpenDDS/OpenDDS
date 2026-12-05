.. news-prs: 5314

.. news-start-section: Fixes
- Fixed XCDR1 content filtering of durable samples resent to late-joining readers misreading fields after a ``@mutable`` union nested in a ``@final`` or ``@appendable`` type.
- Fixed content filtering of durable samples resent to late-joining readers ignoring the filter for fields after a nested ``@mutable`` struct.
.. news-end-section

.. news-start-section: Removals
- Removed the stale "unsupported combination of XCDR1 encoding and appendable extensibility" discovery warning.
.. news-end-section
