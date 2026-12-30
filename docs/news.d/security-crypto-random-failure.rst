.. news-prs: 5409

.. news-start-section: Security
- The built-in cryptographic plugin now reports an error if OpenSSL fails to generate random bytes, instead of continuing with unset or predictable keys, salts, session ids, or initialization vectors.
- If the cryptographic plugin fails to encode a sample's payload, RTPS/UDP now drops the sample and logs an error instead of sending the payload unprotected.

.. news-end-section
