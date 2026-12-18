.. news-prs: 5357

.. news-start-section: Security
- RTPS bitmap set deserialization now rejects every ``numBits`` value larger than the 256-bit maximum.
  Values of 4294967265 (``0xFFFFFFE1``) and above wrapped a size calculation and were accepted with an empty bitmap, which could make ``rtps_udp`` read far past the end of it.

.. news-end-section
