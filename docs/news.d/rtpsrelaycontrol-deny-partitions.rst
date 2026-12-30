.. news-prs: 5138

.. news-start-section: Additions
- ``RtpsRelayControl`` can now deny client partitions: ``RtpsRelay`` instances stop responding to STUN requests from clients in those partitions, so that the clients move to another relay.

  - A new option ``-Deny`` specifies a single denied partition.
    Multiple ``-Deny`` options can be used within a single invocation of ``RtpsRelayControl``.
  - A new option ``-DeniedPartitionsReadersCount`` specifies the number of readers to wait for before sending
    the denied partitions.

.. news-end-section
