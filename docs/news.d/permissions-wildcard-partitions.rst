.. news-prs: none

.. news-start-section: Security
- The built-in access control plugin now checks a DataWriter or DataReader partition name containing wildcards as all the partitions it can match.
  A deny rule applies if the name could match any of the rule's partitions, and an allow rule needs one of its partitions to cover the name; see :ref:`dds_security--partitions`.

.. news-end-section
