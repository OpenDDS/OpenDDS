.. news-prs: 5279

.. news-start-section: Fixes
- DataReaders now remove samples from their cache when their LIFESPAN expires, so read and take no longer return expired samples, as DDS specifies.
  Before, LIFESPAN was only checked when a sample arrived, and ``rtps_udp`` DataReaders didn't apply it at all.
  ``rtps_udp`` DataReaders now use the LIFESPAN QoS that the matched DataWriter announces in discovery.
  Expiration is measured from the sample's source timestamp, so it depends on the writer's and reader's clocks agreeing.

.. news-end-section
