.. news-prs: 5256

.. news-start-section: Additions
- Added :cfg:prop:`[rtps_discovery]UseRtpsDurationFraction` to send and interpret the fractional seconds of ``Duration_t`` QoS values in discovery as RTPS specifies.
  By default OpenDDS still uses nanoseconds in that field, so OpenDDS and other DDS implementations misread each other's deadline, latency budget, liveliness, reliability, lifespan, time-based filter, and durability service durations that aren't a whole number of seconds.
  OpenDDS participants from this release on detect each other's setting, so they interoperate with and without the option.

  - *Backwards Compatibility Note*: Earlier OpenDDS releases misread these durations from participants that enable the option.

.. news-end-section
