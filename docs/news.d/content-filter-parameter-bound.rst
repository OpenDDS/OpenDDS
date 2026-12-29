.. news-prs: 5370

.. news-start-section: Security
- A content filter expression that uses an expression parameter the subscriber didn't provide is now rejected when the filter is evaluated, instead of reading past the end of the parameter sequence.
  The sample is delivered to that subscriber instead of being filtered.
- ``DataWriter::write()`` no longer lets an exception from evaluating a subscriber's content filter escape to the application; the sample is sent to that subscriber unfiltered.

.. news-end-section
