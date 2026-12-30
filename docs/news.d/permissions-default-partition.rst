.. news-prs: none

.. news-start-section: Security
- The built-in access control plugin now treats a DataWriter or DataReader with an empty partition list (the default partition) as being in the empty-string partition when checking permissions that list partitions.
  Previously such an entity was allowed by any allow rule for the topic, and deny rules whose partitions match the empty-string partition (such as ``*``) didn't apply to it.
  Permissions that list partitions must now include an empty ``<partition>`` (or a matching pattern such as ``*``) to allow the default partition; see :ref:`dds_security--partitions`.

.. news-end-section
