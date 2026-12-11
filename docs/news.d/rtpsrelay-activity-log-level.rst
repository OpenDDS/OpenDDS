.. news-prs: 5315
.. news-start-section: Additions
.. news-start-section: RtpsRelay
- Added :option:`RtpsRelay -ActivityLogLevel` to choose how much RtpsRelay activity is logged, from none (0) to expiration and refresh processing (4).
  The default is 1, so the RtpsRelay now logs client lifecycle events by default.
  Set it to 0 to log no activity, as before.
.. news-end-section
.. news-end-section

.. news-start-section: Deprecations
.. news-start-section: RtpsRelay
- :option:`RtpsRelay -LogActivity` is deprecated in favor of :option:`RtpsRelay -ActivityLogLevel`, which takes precedence when both are given.
.. news-end-section
.. news-end-section
