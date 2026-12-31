.. news-prs: 0

.. news-start-section: Security
- Fixed a read of an unset union member when a remote participant answers a ``getTypeDependencies`` request with a reply whose return code is not ``RETCODE_OK``.
  The reply carries no ``dependent_typeids`` in that case, and ``Sedp::TypeLookupReplyReader::process_get_dependencies_reply`` read them anyway.

.. news-end-section
