.. news-prs: none

.. news-start-section: Security
- The built-in access control plugin now applies only the first matching domain rule and topic rule in the governance document when checking participants, topics, and endpoints.
  Previously a later matching rule could cause access control to be skipped.
  If only a later matching domain rule has a topic rule for a topic, that topic no longer gets its security attributes from that rule and is now rejected.

.. news-end-section
