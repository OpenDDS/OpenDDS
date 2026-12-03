.. news-prs: none

.. news-start-section: Fixes
- Partition names and permissions patterns with a ``[`` that has no closing ``]`` now match ``[`` as a plain character instead of reading past the end of the pattern.
- Content filter ``LIKE`` patterns no longer treat ``[`` as the start of a character class, since only ``%`` and ``_`` are wildcards there.

.. news-end-section
