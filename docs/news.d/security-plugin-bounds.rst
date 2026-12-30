.. news-prs: 5332

.. news-start-section: Security
- The built-in cryptographic plugin now rejects a protected submessage whose length is zero or larger than the received data, and requires its CryptoContent to fit within the SEC_BODY submessage.
- Encrypted RTPS messages, submessages, and serialized payloads whose CryptoContent length exceeds the received data, or is too large to decrypt, are now rejected by the built-in cryptographic plugin.

.. news-end-section
