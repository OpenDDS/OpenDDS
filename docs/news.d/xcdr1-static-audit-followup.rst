.. news-prs: 5314

.. news-start-section: Fixes
- Fixed XCDR1 content filtering of durable samples resent to late-joining readers misreading fields after a ``@mutable`` union nested in a ``@final`` or ``@appendable`` type.
- Fixed content filtering of durable samples resent to late-joining readers ignoring the filter for fields after a nested ``@mutable`` struct.
- Discovery no longer logs a stale "unsupported combination of XCDR1 encoding and appendable extensibility" warning when matching an XCDR1 writer of an ``@appendable`` type.
.. news-end-section
