.. news-prs: TBD

.. news-start-section: Security
- Subject names in permissions grants are now matched as specified by DDS Security 1.2: the order of the attributes doesn't matter. (:ref:`subject name <dds_security--subject-name>`)

  - A grant written in RFC 4514 order now matches a certificate whose subject lists the attributes in the opposite order.
  - Values can contain ``+`` and ``,`` when no attribute name and ``=`` follow them, for example ``O=R+D Labs``.
  - A ``\`` followed by two hexadecimal digits in a ``subject_name`` is now an RFC 4514 hex escape.
  - Grants whose subject names only differ in attribute order are now duplicates, so only the first one is used.
  - Certificate subjects with values that OpenSSL writes in quotes or with hex escapes now parse.
  - An empty attribute value no longer throws an exception.
.. news-end-section
