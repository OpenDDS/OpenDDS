.. news-prs: none

.. news-start-section: Fixes
- ``SequenceNumberSet`` and ``FragmentNumberSet`` with more than 256 bits are now also rejected when serializing.
- Fixed ``rtps_udp`` handling of a GAP or ACKNACK sequence number set whose set bits end on a 32-bit boundary followed by an all-zero word, which marked the following sequence numbers as included.
- Sequence number sets that start near the largest sequence number no longer overflow when they're recorded.

.. news-end-section
