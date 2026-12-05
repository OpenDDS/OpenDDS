.. news-prs: 5329

.. news-start-section: Fixes
- Fixed a data race where the participant's liveliness timers and ``DomainParticipant::assert_liveliness`` read a publisher's data writers while another thread created or deleted a data writer.
  This also removes a possible deadlock between the ``MANUAL_BY_PARTICIPANT`` liveliness timer and ``DomainParticipant::delete_contained_entities``.
- Fixed a deadlock when ``DataWriter::assert_liveliness`` was called on ``MANUAL_BY_PARTICIPANT`` data writers from more than one thread.
- Fixed ``DomainParticipant::enable`` reading its topics, publishers, and subscribers without their locks.

.. news-end-section
