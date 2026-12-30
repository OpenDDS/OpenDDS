.. news-prs: none

.. news-start-section: Security
- Hardened RTPS reliability processing in ``rtps_udp`` against sequence number and fragment values from remote participants:

  - Work done for heartbeats and gaps is bounded by the number of stored fragmented samples instead of by the sequence number range they cover.
  - Fragment negative acknowledgements are generated for a bounded window of each sample's fragments at a time.

.. news-end-section
