.. news-prs: none

.. news-start-section: Security
- Permissions are now checked again when a discovered remote DataWriter or DataReader changes its QoS.
  If the new QoS isn't allowed, the remote endpoint is unmatched and removed as if it had been disposed.
- Changing the partition of a Publisher or Subscriber with ``set_qos`` now checks the permissions of its DataWriters or DataReaders.
  If the new partition isn't allowed for any of them, ``set_qos`` returns ``RETCODE_NOT_ALLOWED_BY_SECURITY`` and nothing is changed.

.. news-end-section
