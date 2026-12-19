.. news-prs: 0

.. news-start-section: Fixes
- Fixed an out-of-bounds write caused by a ``DATA_FRAG`` submessage with a ``fragmentStartingNum`` near the 32-bit maximum.
  The fragment range it implied overflowed and got past the check in ``RtpsSampleHeader``, leaving the reassembly buffer list out of order.

.. news-end-section
