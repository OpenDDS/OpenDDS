.. news-prs: none

.. news-start-section: Security
- With DDS Security, participant, datawriter and datareader crypto tokens in a volatile message are now ignored if they are for a different participant than the one the message came from.
  Volatile messages with more than 8 crypto tokens are also ignored.
- A protected submessage is now only accepted if it was decoded with the key of the datawriter or datareader it comes from.
- RTPS-protected messages that change their source with INFO_SRC are now dropped.
- Crypto tokens for undiscovered endpoints are only kept for discovered participants, and are removed when that participant is removed or ignored, or the endpoint is ignored or disposed.
  The number of endpoints per participant whose tokens are kept is limited by :cfg:prop:`[rtps_discovery]MaxPendingCryptoTokensPerParticipant`.

.. news-end-section
