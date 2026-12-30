.. news-prs: none

.. news-start-section: Security
- With DDS Security, the authentication handshake now fails if the participant GUID in the handshake doesn't match the participant being authenticated.
- Participant permissions are now checked again when an authenticated participant re-authenticates.
  If the checks fail, the participant is removed.
- Secure participant, publication, and subscription discovery data and secure liveliness data are now ignored if they describe a participant other than the one named as the sender in the RTPS message.
- Handshake message sequence numbers are now only recorded for handshake messages that were accepted by the authentication plugin, and are reset when a new authentication attempt starts.
- Repeated authentication requests are now detected by their content instead of their sequence number.
- If re-authentication of an authenticated participant times out, the existing session is now kept instead of the participant being removed or treated as unauthenticated.
  If it timed out waiting for the final handshake message, one more attempt is started that sends the local authentication request, so a participant that lost the session can authenticate again.
- Best-effort sequence number filtering no longer applies to the participant stateless message reader.

.. news-end-section
