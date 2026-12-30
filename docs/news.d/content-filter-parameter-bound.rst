.. news-prs: 5370 5428

.. news-start-section: Security
- A content filter expression that uses an expression parameter the subscriber didn't provide no longer reads past the end of the parameter sequence.
  Evaluating it fails instead, so the sample doesn't match and OpenDDS logs a warning the first time.
  When a data writer resends durable data to a late-joining reader, the sample is sent unfiltered instead.
- ``DataWriter::write()`` no longer lets an exception from evaluating a subscriber's content filter escape to the application.

.. news-end-section
