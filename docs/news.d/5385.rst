.. news-prs: none

.. news-start-section: Security
- Topic and partition expressions in permissions and governance documents now match as POSIX ``fnmatch()`` does.
  Before, a ``*`` followed by more of the pattern could fail to match, for example ``*ab`` didn't match ``aab``, so an allow rule could deny access and a deny rule could let a topic or partition through to a later allow rule.
  An expression that ends with ``\`` now never matches, as POSIX requires, where before ``a\`` matched ``a\``.
.. news-end-section

.. news-start-section: Fixes
- Partition names and content filter ``like`` patterns now match as POSIX ``fnmatch()`` does, using OpenDDS's own implementation instead of ``ACE::wild_match()``.
  This fixes ``*`` followed by more of the pattern, reversed ranges, ``\`` inside brackets, and ranges that end at character 127, and adds ``^`` negation and classes like ``[[:digit:]]``.
  See :ref:`fnmatch-exprs`.
- A partition name with a ``[`` that isn't part of a bracket expression is no longer treated as a pattern.
  A partition name with an escaped ``\`` followed by a wildcard, such as ``a\\*``, is now treated as a pattern.
- In content filter ``like`` patterns, ``[^...]``, ``[[:class:]]``, ``[.c.]`` and ``[=c=]`` now have their ``fnmatch()`` meanings.

.. news-start-section: RtpsRelay
- The RtpsRelay now matches partitions the same way OpenDDS does.
  Before, it disagreed on some patterns, such as ``[a-]``, a ``*`` at the end of a pattern could also match names stored before it, and a partition with a range ending at character 127 made it stop responding.
- Looking up a partition in the RtpsRelay no longer takes exponential time when partition patterns have many ``*``.
.. news-end-section
.. news-end-section
