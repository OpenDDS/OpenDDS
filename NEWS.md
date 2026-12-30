# OpenDDS Releases

## Version 3.35.0 of OpenDDS

Released 2026-12-30

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/v3.35.0).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/v3.35.0).

### Additions

- `RtpsRelayControl` can now deny client partitions: `RtpsRelay` instances stop responding to STUN requests from clients in those partitions, so that the clients move to another relay. ([PR #5138](https://github.com/OpenDDS/OpenDDS/pull/5138))
  - A new option `-Deny` specifies a single denied partition.
    Multiple `-Deny` options can be used within a single invocation of `RtpsRelayControl`.
  - A new option `-DeniedPartitionsReadersCount` specifies the number of readers to wait for before sending
    the denied partitions.
- RtpsRelay
  - When security is enabled, the RtpsRelay can cache a client's partitions and use them in its later sessions to forward the client's messages before the client finishes discovery with the relay. ([PR #5212](https://github.com/OpenDDS/OpenDDS/pull/5212))
    [`RtpsRelay -CertificateIdPattern`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-CertificateIdPattern) selects the clients whose partitions are cached.
    [`RtpsRelay -SynchronizeAsyncDiscoveryCache`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-SynchronizeAsyncDiscoveryCache), [`RtpsRelay -AsyncDiscoveryCacheTimeout`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AsyncDiscoveryCacheTimeout), [`RtpsRelay -AsyncDiscoveryRemoteCacheTimeout`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AsyncDiscoveryRemoteCacheTimeout), and [`RtpsRelay -LogAsyncDiscovery`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogAsyncDiscovery) configure the cache.
  - Added [`RtpsRelay -EarlyAdmissionQueueFreeup`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-EarlyAdmissionQueueFreeup) to remove a client's admission queue entry early when one of its readers or writers is no longer alive, which suggests the client is disconnecting. ([PR #5242](https://github.com/OpenDDS/OpenDDS/pull/5242))
    It's disabled by default.
  - Added [`RtpsRelay -UtilizationLimitTolerance`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-UtilizationLimitTolerance), the number of consecutive times a thread can exceed [`RtpsRelay -UtilizationLimit`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-UtilizationLimit) before the RtpsRelay rejects new client participants. ([PR #5305](https://github.com/OpenDDS/OpenDDS/pull/5305))
    The default is 2; set it to 0 to reject new clients the first time a thread exceeds the limit, as before.
  - Added [`RtpsRelay -ActivityLogLevel`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-ActivityLogLevel) to choose how much RtpsRelay activity is logged, from none (0) to expiration and refresh processing (4). ([PR #5315](https://github.com/OpenDDS/OpenDDS/pull/5315))
    The default is 1, so the RtpsRelay now logs client lifecycle events by default.
    Set it to 0 to log no activity, as before.
- Added `OpenDDS::XTypes::load_xml_type` in [`dds/DCPS/XTypes/XmlTypeProvider.h`](https://github.com/OpenDDS/OpenDDS/blob/v3.35.0/dds/DCPS/XTypes/XmlTypeProvider.h) to create a `DynamicType` from a DDS-XML type definition. ([PR #5217](https://github.com/OpenDDS/OpenDDS/pull/5217), [PR #5243](https://github.com/OpenDDS/OpenDDS/pull/5243), [PR #5308](https://github.com/OpenDDS/OpenDDS/pull/5308))
  - This is considered experimental, so it might change in future releases.
  - It's in the new `OpenDDS_XTypes_Xml` library, which is built when OpenDDS is built with Xerces (MPC: `opendds_optional_xtypes_xml`, CMake: `OpenDDS::XTypes_Xml`).
  - Bitmasks are appendable unless their `extensibility` is `final`, and `append` is accepted as a spelling of `appendable`.
- Added `OpenDDS::XTypes::dynamic_data_from_json`, `dynamic_data_from_json_file`, and `dynamic_data_to_json` in [`dds/DCPS/XTypes/DynamicDataJson.h`](https://github.com/OpenDDS/OpenDDS/blob/v3.35.0/dds/DCPS/XTypes/DynamicDataJson.h) to read and write `DynamicData` as JSON. ([PR #5217](https://github.com/OpenDDS/OpenDDS/pull/5217), [PR #5375](https://github.com/OpenDDS/OpenDDS/pull/5375))
  - These are considered experimental, so they might change in future releases.
  - They're only available when OpenDDS is built with RapidJSON.
  - `float128` values are written as a hex string of the little-endian IEEE 754 binary128 bytes, which is what the OMG dds-xtypes interoperability test data uses.
    DDS-JSON 1.0 calls for a base64 string but doesn't say what it encodes, so this representation might change in a future release.
- Implemented `DynamicData::equals`, which wasn't supported before. ([PR #5217](https://github.com/OpenDDS/OpenDDS/pull/5217), [PR #5375](https://github.com/OpenDDS/OpenDDS/pull/5375))
- Added [`[rtps_discovery] UseRtpsDurationFraction`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-UseRtpsDurationFraction) to send and interpret the fractional seconds of `Duration_t` QoS values in discovery as RTPS specifies. ([PR #5256](https://github.com/OpenDDS/OpenDDS/pull/5256))
  By default OpenDDS still uses nanoseconds in that field, so OpenDDS and other DDS implementations misread each other's deadline, latency budget, liveliness, reliability, lifespan, time-based filter, and durability service durations that aren't a whole number of seconds.
  OpenDDS participants from this release on detect each other's setting, so they interoperate with and without the option.
  - *Backwards Compatibility Note*: Earlier OpenDDS releases misread these durations from participants that enable the option.
- RTPS discovery and the `rtps_udp` transport can be restricted to IPv4 or IPv6 using [`[rtps_discovery] AddressFamily`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-AddressFamily) and [`[transport] AddressFamily (rtps_udp)`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-AddressFamily). ([PR #5261](https://github.com/OpenDDS/OpenDDS/pull/5261))
- DDS Security plugins can now be loaded from shared libraries, so a custom implementation of one security interface can be combined with the built-in implementations of the others. ([PR #5262](https://github.com/OpenDDS/OpenDDS/pull/5262), [PR #5368](https://github.com/OpenDDS/OpenDDS/pull/5368))
  See [External Security Plugins](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#run-time-configuration-security-plugin-options).
  - [`[security_plugin]`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-sec-security_plugin) sections declare plugin libraries, and [`[security]`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-sec-security) sections select the plugin for each security interface.
  - [`DCPSGlobalSecurityConfig`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSGlobalSecurityConfig) selects a process-wide security configuration, like [`DCPSGlobalTransportConfig`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSGlobalTransportConfig).
  - Plugins implement OpenDDS's DDS Security 1.1-based C++ interfaces, which aren't a stable ABI across OpenDDS releases.
- Added XCDR1 support to the [Dynamic Language Binding](https://opendds.readthedocs.io/en/v3.35.0/devguide/xtypes.html#xtypes-dynamic-language-binding), including appendable and mutable DynamicData types and XCDR1 parameter-list processing. ([PR #5284](https://github.com/OpenDDS/OpenDDS/pull/5284))
  `DynamicTypeSupport` now advertises both XCDR1 and XCDR2 as supported data representations.
  DynamicData maps are supported with XCDR1 and XCDR2, including maps with constructed values and maps nested in other collections.
  See [XCDR1 Support](https://opendds.readthedocs.io/en/v3.35.0/devguide/xtypes.html#xtypes-xcdr1-support) for details.
- Appendable and mutable structs and unions now report a finite `serialized_size_bound()` and `key_only_serialized_size_bound()` when their contents are bounded. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
  This lets a `DataWriter` for such a topic use its preallocated sample buffers instead of always allocating from the heap.
- Sequences can now be used as `@key` fields, directly or in a nested key struct, including sequences of structs and unions. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
  A union element contributes only its discriminator.
  Unlike an array, a sequence key is treated as a single key value, since its length isn't known at compile time.
- Character classes in content filter `LIKE` patterns are now documented as an OpenDDS extension. ([PR #5364](https://github.com/OpenDDS/OpenDDS/pull/5364))
  A filter expression with one in a literal pattern has the filter class name `OPENDDSSQL`, and a warning is logged when an expression parameter has one, unless [`DCPSWarnLikeCharacterClasses`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSWarnLikeCharacterClasses) is `0`.

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 6/TAO 2 from 6.5.24 to [6.5.25](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-6_5_25).
  - Updated ACE 8/TAO 4 from 8.0.6 to [8.0.8](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_8).
  - Fixed building with the ACE/TAO master branch, which changed the TAO IDL front-end APIs, `XMLSchema::string` construction, and how ACE XML_Utils exposes the Xerces namespace. ([PR #5326](https://github.com/OpenDDS/OpenDDS/pull/5326), [PR #5327](https://github.com/OpenDDS/OpenDDS/pull/5327), [PR #5359](https://github.com/OpenDDS/OpenDDS/pull/5359))
- Fixed building with security enabled against OpenSSL 4. ([PR #5418](https://github.com/OpenDDS/OpenDDS/pull/5418))

### Deprecations

- RtpsRelay
  - [`RtpsRelay -LogActivity`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogActivity) is deprecated in favor of [`RtpsRelay -ActivityLogLevel`](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-ActivityLogLevel), which takes precedence when both are given. ([PR #5315](https://github.com/OpenDDS/OpenDDS/pull/5315))

### Removals

- Removed the DCPS Information Repository's undocumented multicast discovery responder, which was enabled by the `MulticastDiscoveryEnabled` environment variable. ([PR #5333](https://github.com/OpenDDS/OpenDDS/pull/5333))
  - It never replied to requests, and a valid request could crash the `DCPSInfoRepo`.
  - The `OpenDDSFederationPort` environment variable, which set the responder's port, is no longer used.
  - Thanks to Zhongwan Lin (@LinZheX) for discovering this.

### Security

- With DDS Security, the authentication handshake now fails if the participant GUID in the handshake doesn't match the participant being authenticated.
- Participant permissions are now checked again when an authenticated participant re-authenticates.
  If the checks fail, the participant is removed.
- Secure participant, publication, and subscription discovery data and secure liveliness data are now ignored if they describe a participant other than the one named as the sender in the RTPS message.
- Handshake message sequence numbers are now only recorded for handshake messages that were accepted by the authentication plugin, and are reset when a new authentication attempt starts.
- Repeated authentication requests are now detected by their content instead of their sequence number.
- If re-authentication of an authenticated participant times out, the existing session is now kept instead of the participant being removed or treated as unauthenticated.
  If it timed out waiting for the final handshake message, one more attempt is started that sends the local authentication request, so a participant that lost the session can authenticate again.
- Best-effort sequence number filtering no longer applies to the participant stateless message reader.
- The built-in authentication plugin now rejects a handshake request whose key agreement algorithm is missing or unsupported.
- Permissions are now checked again when a discovered remote DataWriter or DataReader changes its QoS.
  If the new QoS isn't allowed, the remote endpoint is unmatched and removed as if it had been disposed.
- Changing the partition of a Publisher or Subscriber with `set_qos` now checks the permissions of its DataWriters or DataReaders.
  If the new partition isn't allowed for any of them, `set_qos` returns `RETCODE_NOT_ALLOWED_BY_SECURITY` and nothing is changed.
- With DDS Security, participant, datawriter and datareader crypto tokens in a volatile message are now ignored if they are for a different participant than the one the message came from.
  Volatile messages with more than 8 crypto tokens are also ignored.
- A protected submessage is now only accepted if it was decoded with the key of the datawriter or datareader it comes from.
- RTPS-protected messages that change their source with INFO_SRC are now dropped.
- Crypto tokens for undiscovered endpoints are only kept for discovered participants, and are removed when that participant is removed or ignored, or the endpoint is ignored or disposed.
  The number of endpoints per participant whose tokens are kept is limited by [`[rtps_discovery] MaxPendingCryptoTokensPerParticipant`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-MaxPendingCryptoTokensPerParticipant).
- The built-in access control plugin now treats a DataWriter or DataReader with an empty partition list (the default partition) as being in the empty-string partition when checking permissions that list partitions.
  Previously such an entity was allowed by any allow rule for the topic, and deny rules whose partitions match the empty-string partition (such as `*`) didn't apply to it.
  Permissions that list partitions must now include an empty `<partition>` (or a matching pattern such as `*`) to allow the default partition; see [partitions](https://opendds.readthedocs.io/en/v3.35.0/devguide/dds_security.html#dds-security-partitions).
- Governance and permissions documents containing a `DOCTYPE` declaration or XML errors are now rejected.
- The built-in authentication plugin now accepts key agreement and signature algorithm names without a trailing null in received handshake messages.
- The built-in access control plugin now applies only the first matching domain rule and topic rule in the governance document when checking participants, topics, and endpoints.
  Previously a later matching rule could cause access control to be skipped.
  If only a later matching domain rule has a topic rule for a topic, that topic no longer gets its security attributes from that rule and is now rejected.
- Hardened RTPS reliability processing in `rtps_udp` against sequence number and fragment values from remote participants:
  - Work done for heartbeats and gaps is bounded by the number of stored fragmented samples instead of by the sequence number range they cover.
  - Fragment negative acknowledgements are generated for a bounded window of each sample's fragments at a time.
- The built-in access control plugin now checks a DataWriter or DataReader partition name containing wildcards as all the partitions it can match.
  A deny rule applies if the name could match any of the rule's partitions, and an allow rule needs one of its partitions to cover the name; see [partitions](https://opendds.readthedocs.io/en/v3.35.0/devguide/dds_security.html#dds-security-partitions).
- Hardened XCDR1 and XCDR2 deserialization against malformed or inconsistent wire data that could otherwise cause excessive allocation, out-of-bounds reads, or undefined behavior. ([PR #5240](https://github.com/OpenDDS/OpenDDS/pull/5240), [PR #5290](https://github.com/OpenDDS/OpenDDS/pull/5290))
  - Deserialized Boolean values are normalized, so a Boolean wire byte other than 0 or 1 no longer produces an invalid `bool` ([Issue #5281](https://github.com/OpenDDS/OpenDDS/issues/5281)).
  - Sequence and map element counts are validated against the remaining serialized size, accounting for element size and alignment, before any container is allocated ([Issue #5289](https://github.com/OpenDDS/OpenDDS/issues/5289)).
  - XCDR2 `DHEADER` sizes, and XCDR1 and XCDR2 mutable member sizes, are enforced as read boundaries, so a delimited object or member that under-reports its size is rejected instead of reading into later data ([Issue #5287](https://github.com/OpenDDS/OpenDDS/issues/5287)).
  - Malformed XCDR1 extended parameter headers, XCDR2 EMHEADER length codes, mutable-union discriminator IDs, and non-empty parameter-list-end sentinels are rejected.

  Forward compatibility is preserved for unknown bitmask bits and, when member names are ignored, for compatible unions whose members use different IDs.
- Fixed unchecked allocations when deserializing `TypeObject` bound and union label sequences, where a small malformed discovery parameter could cause a multi-gigabyte allocation. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
- Type assignability checks and `DynamicType` alias resolution now bound alias chains, so a cyclic alias received from a remote participant is treated as not assignable instead of recursing without limit. ([PR #5331](https://github.com/OpenDDS/OpenDDS/pull/5331))
- The built-in cryptographic plugin now rejects a protected submessage whose length is zero or larger than the received data, and requires its CryptoContent to fit within the SEC_BODY submessage. ([PR #5332](https://github.com/OpenDDS/OpenDDS/pull/5332))
- Encrypted RTPS messages, submessages, and serialized payloads whose CryptoContent length exceeds the received data, or is too large to decrypt, are now rejected by the built-in cryptographic plugin. ([PR #5332](https://github.com/OpenDDS/OpenDDS/pull/5332))
- Limited how deeply nested received data can be, so deeply nested or recursive input can't exhaust the stack. ([PR #5350](https://github.com/OpenDDS/OpenDDS/pull/5350))
  - Generated deserialization, `TypeIdentifier` deserialization, dynamic data reading, and JSON input for dynamic data reject structs, unions, and collections nested deeper than [`DCPSMaxNestingDepth`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSMaxNestingDepth), which defaults to 256.
  - Content filter and query expressions are limited to the same number of parentheses and `AND`, `OR`, and `NOT` operators.
  - Validating a received dynamic data sample now takes linear time in the number of collection elements instead of quadratic time.

  Applications with recursive types nested deeper than the default can raise [`DCPSMaxNestingDepth`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSMaxNestingDepth).
- The TypeLookup service now checks what it receives before caching it. ([PR #5353](https://github.com/OpenDDS/OpenDDS/pull/5353))
  - A reply is only used if it comes from the participant the request was sent to, on the same secure or non-secure endpoint, and is the same kind of reply as the request.
  - A `TypeObject` is only cached if hashing it gives its `TypeIdentifier`, and the members of a strongly connected component are only cached together once all of them match.
    This can be turned off with [`DCPSValidateTypeObjects`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSValidateTypeObjects).
  - A mapping from a complete to a minimal `TypeIdentifier` is only cached if converting the complete `TypeObject` gives that minimal `TypeIdentifier`.

  Requests for a strongly connected component no longer trust its length, so they can't make the service use excessive memory, and replies include all of its members or none.
- `TypeObject`s received through the TypeLookup service are now removed once every participant that sent them has been removed, so a long-running process no longer keeps the types of every peer it has seen. ([PR #5355](https://github.com/OpenDDS/OpenDDS/pull/5355))
  Types used by a `DynamicType` the application got from `DomainParticipant::get_dynamic_type` are kept.
  Added [`DCPSMaxTypeObjectsPerParticipant`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSMaxTypeObjectsPerParticipant), default 10000, to limit how many `TypeObject`s are cached from each remote participant.
- `DynamicType`s built from types received from peers, by `DomainParticipant::get_dynamic_type` and by recorders, are now checked before use. ([PR #5356](https://github.com/OpenDDS/OpenDDS/pull/5356))
  A type that is incomplete, contains itself without an optional member or a sequence or map in between, or is nested deeper than [`DCPSMaxNestingDepth`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-common-DCPSMaxNestingDepth) is rejected.
  Such types could make reading, comparing, or creating data recurse without end.
- RTPS bitmap set deserialization now rejects every `numBits` value larger than the 256-bit maximum. ([PR #5357](https://github.com/OpenDDS/OpenDDS/pull/5357))
  Values of 4294967265 (`0xFFFFFFE1`) and above wrapped a size calculation and were accepted with an empty bitmap, which could make `rtps_udp` read far past the end of it.
- A content filter expression that uses an expression parameter the subscriber didn't provide no longer reads past the end of the parameter sequence. ([PR #5370](https://github.com/OpenDDS/OpenDDS/pull/5370))
  Evaluating it fails instead, so the sample doesn't match and OpenDDS logs a warning the first time.
  When a data writer resends durable data to a late-joining reader, the sample is sent unfiltered instead.
- `DataWriter::write()` no longer lets an exception from evaluating a subscriber's content filter escape to the application. ([PR #5370](https://github.com/OpenDDS/OpenDDS/pull/5370))
- Topic and partition expressions in permissions and governance documents now match as POSIX `fnmatch()` does. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
  Before, a `*` followed by more of the pattern could fail to match, for example `*ab` didn't match `aab`, so an allow rule could deny access and a deny rule could let a topic or partition through to a later allow rule.
  An expression that ends with `\` now never matches, as POSIX requires, where before `a\` matched `a\`.
- Fixed an out-of-bounds write in fragment reassembly caused by a `DATA_FRAG` whose fragment numbers wrap past the 32-bit maximum. ([PR #5391](https://github.com/OpenDDS/OpenDDS/pull/5391))
- Subject names in permissions grants, and the identity CA subject name in remote identity tokens (`dds.ca.sn`), now also match when their RDNs are in the reverse order, so a grant written in RFC 4514 order matches the certificate's subject. ([subject name](https://opendds.readthedocs.io/en/v3.35.0/devguide/dds_security.html#dds-security-subject-name)) ([PR #5392](https://github.com/OpenDDS/OpenDDS/pull/5392))
  - Values can contain `+` and `,` when no attribute name and `=` follow them, for example `O=R+D Labs`.
    Text made only of digits and dots, or nothing, before an `=` counts as an attribute name.
  - A `\` followed by two hexadecimal digits in a `subject_name` is now an RFC 4514 hex escape.
    A `\` followed by any other letter or digit, or a value that starts with an unescaped `#`, is now invalid.
  - If two grants in a permissions document have subject names that are the same RDNs in reverse order, neither is used, and a warning is logged.
  - The certificate's subject is now read from the certificate rather than from OpenSSL's printed form of it.
    Values with special characters now match, and a certificate with a subject value that isn't a string never matches.
- The built-in cryptographic plugin now reports an error if OpenSSL fails to generate random bytes, instead of continuing with unset or predictable keys, salts, session ids, or initialization vectors. ([PR #5409](https://github.com/OpenDDS/OpenDDS/pull/5409))
- If the cryptographic plugin fails to encode a sample's payload, RTPS/UDP now drops the sample and logs an error instead of sending the payload unprotected. ([PR #5409](https://github.com/OpenDDS/OpenDDS/pull/5409))

### Fixes

- Fixed XTypes issues found by the OMG dds-xtypes interoperability tests. ([PR #5238](https://github.com/OpenDDS/OpenDDS/pull/5238), [PR #5283](https://github.com/OpenDDS/OpenDDS/pull/5283), [PR #5307](https://github.com/OpenDDS/OpenDDS/pull/5307))
  - Type assignability now honors `ignore_sequence_bounds`, `ignore_string_bounds`, and `prevent_type_widening` in `TypeConsistencyEnforcementQosPolicy`, and checks that union default and case labels are compatible.
  - Reading `DynamicData` now applies `@try_construct` (`TRIM`, `USE_DEFAULT`, and `DISCARD`) to strings, sequences, and enums that are out of bounds or have unknown values.
  - With [`opendds_idl -Gxtypes-complete`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Gxtypes-complete), registering a type now records the complete-to-minimal `TypeIdentifier` mappings of its types, and TypeLookup `getTypes` replies include them.
    Recursive types have no mapping, and a warning names them.
  - *Backwards Compatibility Note*: Readers whose `TypeConsistencyEnforcementQosPolicy` sets `ignore_sequence_bounds` or `ignore_string_bounds` to false, or `prevent_type_widening` to true, now reject writers that violate those settings, which they matched before.
    With the default policy, which ignores bounds, the string, sequence, and map bounds of `@key` members are no longer checked, and `@final` unions no longer match if only one of them has a default member.
- Fixed [`[rtps_discovery] Ipv6SedpMulticastAddress`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-Ipv6SedpMulticastAddress) not being applied to SEDP, and [`[rtps_discovery] SpdpSendAddrs`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SpdpSendAddrs) not accepting IPv6 addresses. ([PR #5257](https://github.com/OpenDDS/OpenDDS/pull/5257))
- The warning logged when falling back to a host's FQDN now names the settings that override it. ([PR #5257](https://github.com/OpenDDS/OpenDDS/pull/5257))
- Fixed [exclusive ownership being shared across topics that use the same type](https://github.com/OpenDDS/OpenDDS/issues/5249), which made DataReaders on one topic drop samples whose key matched an instance owned on another topic. ([PR #5260](https://github.com/OpenDDS/OpenDDS/pull/5260))
- `DCPSInfoRepo` now skips, with a warning, persisted entries that [fail to decode](https://github.com/OpenDDS/OpenDDS/issues/5232) instead of using partially decoded values. ([PR #5275](https://github.com/OpenDDS/OpenDDS/pull/5275), [PR #5339](https://github.com/OpenDDS/OpenDDS/pull/5339), [PR #5351](https://github.com/OpenDDS/OpenDDS/pull/5351))
- DataReaders now remove samples from their cache when their LIFESPAN expires, so read and take no longer return expired samples, as DDS specifies. ([PR #5279](https://github.com/OpenDDS/OpenDDS/pull/5279))
  Before, LIFESPAN was only checked when a sample arrived, and `rtps_udp` DataReaders didn't apply it at all.
  `rtps_udp` DataReaders now use the LIFESPAN QoS that the matched DataWriter announces in discovery.
  Expiration is measured from the sample's source timestamp, so it depends on the writer's and reader's clocks agreeing.
- Fixed a Linux network interface monitoring issue where a brief link down/up flap could permanently lose multicast connectivity because NetworkManager doesn't always re-announce the interface's address on such a flap. ([PR #5292](https://github.com/OpenDDS/OpenDDS/pull/5292))
- Fixed [whitespace around the elements of comma-separated config values](https://github.com/OpenDDS/OpenDDS/issues/1470) being treated as part of each element. ([PR #5293](https://github.com/OpenDDS/OpenDDS/pull/5293))
  For example, `transports=net1, net2` in a `[config/…]` section now finds `net2` instead of failing with "The inst ( net2) in [config/…] section is undefined."
- Fixed `DomainParticipant::delete_multitopic` [deleting this participant's multitopic](https://github.com/OpenDDS/OpenDDS/issues/2059) when passed a multitopic with a matching name that belongs to a different participant. ([PR #5297](https://github.com/OpenDDS/OpenDDS/pull/5297))
  It now returns `RETCODE_PRECONDITION_NOT_MET` in that case.
- Fixed the values of the `TypeConsistencyEnforcementQosPolicyKind_t` constants: `DISALLOW_TYPE_COERCION` and `ALLOW_TYPE_COERCION` are now `0` and `1`, as DDS-XTypes specifies, instead of `1` and `2`. ([PR #5299](https://github.com/OpenDDS/OpenDDS/pull/5299))
  Other vendors misinterpreted a non-default `TypeConsistencyEnforcementQosPolicy` sent by OpenDDS DataReaders, and OpenDDS misinterpreted theirs.
  - *Backwards Compatibility Note*: OpenDDS still interprets the policy sent by DataReaders in older releases correctly, but those releases misinterpret the policy sent by OpenDDS DataReaders.
    Enable [`[rtps_discovery] UseLegacyTypeConsistencyKind`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-UseLegacyTypeConsistencyKind) when DataReaders with a non-default policy must match DataWriters in older releases.
- Union `MemberId` numbering now reserves ID 0 for the discriminator and starts case members at 1, per XTypes 7.2.2.4.4.3 and 7.3.1.2.1.1. ([PR #5300](https://github.com/OpenDDS/OpenDDS/pull/5300))
  - *Backwards Compatibility Note*: This changes the equivalence hash of every union type and the wire representation of mutable unions.
    A reader and writer on opposite sides of this change will see `INCONSISTENT_TOPIC` for union types and any types that contain them.
    They can still match if the reader enables `ignore_member_names` in its `TypeConsistencyEnforcementQosPolicy`.
    For a newer reader, its participant must also enable [`[rtps_discovery] UseLegacyTypeConsistencyKind`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-UseLegacyTypeConsistencyKind).
- Union discriminators and `@key` struct members are now always marked must-understand, per XTypes 7.2.2.4.4.4.6 and 7.2.2.4.4.4.8 respectively. ([PR #5300](https://github.com/OpenDDS/OpenDDS/pull/5300))
  This changes the equivalence hash of keyed struct types, but they remain assignable across versions.
  Serialized mutable unions now set the must-understand flag on the discriminator, which older versions ignore.
- Fixed generated union deserialization, `set_default`, and `vread` code that could set a union's discriminator to select a member that hadn't been constructed. ([PR #5301](https://github.com/OpenDDS/OpenDDS/pull/5301))
  - With versions of tao_idl that no longer zero union storage in the default constructor, this could free invalid memory and crash.
- Fixed the CDR encapsulation header declaring padding bytes at the end of a serialized sample that were never written. ([PR #5306](https://github.com/OpenDDS/OpenDDS/pull/5306))
  This affected any encapsulated sample whose length wasn't a multiple of 4 bytes, most visibly with `@appendable` and `@mutable` types.
  Peers that use the declared padding to determine where the serialized data ends, as DDS-XTypes 1.3 §7.6.3.1.2 requires, would see the sample as truncated.
  The builtin TypeLookup, liveliness, and security messages now declare and write this padding too.
- Readers now exclude declared padding from the serialized data when the padding is present, so it can't be read as a member of an XCDR1 `@appendable` type. ([PR #5306](https://github.com/OpenDDS/OpenDDS/pull/5306))
  Samples from older OpenDDS writers, which declare the padding without writing it, are still read in full.
  - *Backwards Compatibility Note*: Older OpenDDS readers don't exclude the padding, so an XCDR1 `@appendable` member that the writer's type lacks may read as zero instead of being absent.
    XCDR2, the default for OpenDDS writers, delimits `@appendable` types and isn't affected.
- Fixed `TypeLookupService` rejecting bitmask TypeObjects with no `BitmaskTypeFlag` set, which some DDS implementations send. ([PR #5308](https://github.com/OpenDDS/OpenDDS/pull/5308))
  As in DDS-XTypes 1.4, no flags now means appendable.
- Fixed `long double` (float128) values being sent as native x87 80-bit bytes instead of IEEE 754 binary128 on platforms such as x86-64 Linux and Intel macOS. ([PR #5311](https://github.com/OpenDDS/OpenDDS/pull/5311))
  - *Backwards Compatibility Note*: On those platforms, `long double` values exchanged with older OpenDDS versions will be misread.
- Fixed `serialized_size_bound()` being too small for `@final` types with `@optional` members or bounded maps, and for XCDR2 arrays and sequences of non-primitive elements under `--default-extensibility final`. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
  Writing such a sample could fail.
- A `DataWriter` now preallocates sample buffers only for types whose serialized size bound is at most 64 KiB; samples of types with larger bounds are allocated by their actual size, like unbounded types. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
  Before, a large bound reserved that many bytes per buffer up front, and a failed preallocation could crash.
- Fixed `DynamicData` key comparison treating array and sequence keys of structs or unions as equal, which merged their instances. ([PR #5313](https://github.com/OpenDDS/OpenDDS/pull/5313))
- Fixed XCDR1 content filtering of durable samples resent to late-joining readers misreading fields after a `@mutable` union nested in a `@final` or `@appendable` type. ([PR #5314](https://github.com/OpenDDS/OpenDDS/pull/5314))
- Fixed content filtering of durable samples resent to late-joining readers ignoring the filter for fields after a nested `@mutable` struct. ([PR #5314](https://github.com/OpenDDS/OpenDDS/pull/5314))
- Discovery no longer logs a stale "unsupported combination of XCDR1 encoding and appendable extensibility" warning when matching an XCDR1 writer of an `@appendable` type. ([PR #5314](https://github.com/OpenDDS/OpenDDS/pull/5314))
- Fixed `DynamicType` member lookups by name failing when built with libc++. ([PR #5316](https://github.com/OpenDDS/OpenDDS/pull/5316))
  libc++ looked up map keys with `std::less<>`, which compared `TAO::String_Manager` member names by pointer instead of using TAO's `std::less` specialization.
- Fixed `opendds_idl` generating wrong `#include` paths for included IDL files with ACE/TAO versions that pass IDL files directly to the preprocessor. ([PR #5317](https://github.com/OpenDDS/OpenDDS/pull/5317))
  `--filename-only-includes` now also applies to included files that aren't under an include path.
- Fixed the TypeLookup service sending an uninitialized reply when a request was addressed to a different instance name. ([PR #5319](https://github.com/OpenDDS/OpenDDS/pull/5319))
  Requesters could not match that reply to their request, so endpoints that needed a type lookup never matched.
- The TypeLookup service now answers requests whose instance name carries this participant's GUID prefix followed by any entity id, as Fast DDS sends. ([PR #5319](https://github.com/OpenDDS/OpenDDS/pull/5319))
  Requests naming the unknown (all zero) GUID are answered only by participants that have the requested types.
- The passive side of the TCP transport now rejects an invalid or too-large setup message. ([PR #5323](https://github.com/OpenDDS/OpenDDS/pull/5323))
- Fixed crashes and wrong return codes when using entities that were created but never enabled. ([PR #5328](https://github.com/OpenDDS/OpenDDS/pull/5328))
  - Deleting a never-enabled `DataWriter`, `DataReader` (including a `MultiTopic` reader), `Topic`, or `DomainParticipant`, or calling `delete_contained_entities` on their parents, now succeeds and cleans them up.
    `delete_publisher` and `delete_subscriber` now count never-enabled writers and readers as contained entities.
  - `DataWriter` and `DataReader` operations such as `write`, `assert_liveliness`, `wait_for_acknowledgments`, `read`, `take`, `get_key_value`, and `wait_for_historical_data` now return `RETCODE_NOT_ENABLED` on a disabled entity.
  - `set_qos` on a never-enabled `DomainParticipant` or `Topic` no longer crashes or fails.
  - `get_builtin_subscriber` on a never-enabled `DomainParticipant` returns nil instead of crashing.
  - `enable` on a deleted `DataWriter` or `DataReader` returns `RETCODE_ALREADY_DELETED`.
    Deleting a never-enabled `DataWriter` or `DataReader` while another thread is enabling it returns `RETCODE_PRECONDITION_NOT_MET`.
- Fixed a data race where the participant's liveliness timers and `DomainParticipant::assert_liveliness` read a publisher's data writers while another thread created or deleted a data writer. ([PR #5329](https://github.com/OpenDDS/OpenDDS/pull/5329))
  This also removes a possible deadlock between the `MANUAL_BY_PARTICIPANT` liveliness timer and `DomainParticipant::delete_contained_entities`.
- Fixed a deadlock when `DataWriter::assert_liveliness` was called on `MANUAL_BY_PARTICIPANT` data writers from more than one thread. ([PR #5329](https://github.com/OpenDDS/OpenDDS/pull/5329))
- Fixed `DomainParticipant::enable` reading its topics, publishers, and subscribers without their locks. ([PR #5329](https://github.com/OpenDDS/OpenDDS/pull/5329))
- Fixed a possible use-after-free when the RTPS/UDP transport looked up an endpoint's security attributes while that endpoint was being removed. ([PR #5330](https://github.com/OpenDDS/OpenDDS/pull/5330))
- Reduced the reassembly work the `multicast` transport does for each gap in received datagrams. ([PR #5334](https://github.com/OpenDDS/OpenDDS/pull/5334))
  Expired partially-received samples are now also discarded at that point.
  - Thanks to Zhongwan Lin (@LinZheX) for discovering this.
- Fixed a lock-order inversion and a race in `DCPSInfoRepo` when it shuts down while participants are still registered. ([PR #5335](https://github.com/OpenDDS/OpenDDS/pull/5335))
- Fixed fragmented samples from writers that put several `DATA_FRAG` submessages in one RTPS message, as Cyclone DDS does. ([PR #5342](https://github.com/OpenDDS/OpenDDS/pull/5342))
  Each received fragment kept the submessages that followed it in the datagram, so the reassembled sample couldn't be deserialized and was dropped.
  With DDS Security this kept a Cyclone DDS participant from authenticating with OpenDDS.
- Choosing an address for a hostname no longer does a reverse DNS lookup when there is only one candidate address. ([PR #5343](https://github.com/OpenDDS/OpenDDS/pull/5343))
- Fixed a race where the internal thread status built-in topic could miss a thread's update made while the status was being collected. ([PR #5345](https://github.com/OpenDDS/OpenDDS/pull/5345))
- The multicast transport no longer crashes when it fails to join its multicast group; the association fails instead. ([PR #5346](https://github.com/OpenDDS/OpenDDS/pull/5346))
- RTPS discovery no longer sends participant announcements after its participant starts shutting down, which could log "Spdp::build_local_pdata: no locators". ([PR #5348](https://github.com/OpenDDS/OpenDDS/pull/5348))
- Changed the default [`[transport] port_offset (multicast)`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-transport-multicast-port_offset) from `49152` to `7405`. ([PR #5354](https://github.com/OpenDDS/OpenDDS/pull/5354))
  - The old default was in the operating system's ephemeral port range, so joining the default multicast group could fail when that port was reserved (for example by Hyper-V on Windows) or already in use.
  - *Backwards Compatibility Note*: Applications using the old and new defaults still match, but no data flows between them, and nothing is logged.
    Set [`[transport] port_offset (multicast)`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-transport-multicast-port_offset) to `49152` to communicate with applications using the old default.
- The built-in authentication plugin no longer rejects remote participants, such as Fast DDS participants, whose identity token formats the identity CA subject name differently. ([PR #5360](https://github.com/OpenDDS/OpenDDS/pull/5360))
- Partition names, permissions patterns and governance topic expressions with a `[` that has no closing `]` now match that `[` as a plain character instead of reading past the end of the pattern. ([PR #5364](https://github.com/OpenDDS/OpenDDS/pull/5364))
- Content filter `LIKE` patterns now treat `\` and a `[` with no closing `]` as plain characters, and `%` and `_` inside a character class match only themselves. ([PR #5364](https://github.com/OpenDDS/OpenDDS/pull/5364))
- An OpenDDS data writer applying a `DDSSQL` filter for another vendor's data reader now treats `[` in a `LIKE` pattern as a plain character, as the specification requires. ([PR #5364](https://github.com/OpenDDS/OpenDDS/pull/5364))
- `SequenceNumberSet` and `FragmentNumberSet` with more than 256 bits are now rejected when serializing, as they already were when deserializing. ([PR #5365](https://github.com/OpenDDS/OpenDDS/pull/5365))
- Fixed `rtps_udp` handling of GAP, ACKNACK and NACK_FRAG sets whose set bits end on a 32-bit boundary followed by an all-zero word. ([PR #5365](https://github.com/OpenDDS/OpenDDS/pull/5365))
  For a GAP, this could make a reader skip samples it hadn't received.
- Sequence number sets that start near the largest sequence number no longer overflow when they're recorded. ([PR #5365](https://github.com/OpenDDS/OpenDDS/pull/5365))
- Under XCDR1, `@optional` members of `@final` and `@appendable` types are now preceded by a member header, as the XTypes specification requires, instead of a boolean presence flag. ([PR #5367](https://github.com/OpenDDS/OpenDDS/pull/5367))
  This makes them interoperable with other implementations, but not with earlier versions of OpenDDS using XCDR1.
- Fixed XCDR1 sizes and reading after a nested `@mutable` type, which leaves the alignment origin at its last member header. ([PR #5367](https://github.com/OpenDDS/OpenDDS/pull/5367))
  When an 8-byte member followed one, the computed size could be too small, so writing could fail, the length in an enclosing `@mutable` member's header could be wrong, and the member was read from the wrong offset.
- Fixed generated code for `@optional` members of `@final` and `@mutable` types and for `@optional` `octet` members, which didn't compile. ([PR #5367](https://github.com/OpenDDS/OpenDDS/pull/5367))
- Fixed a crash when `Cached_Allocator_With_Overflow` couldn't allocate its pool, for example when the safety profile memory pool is exhausted. ([PR #5369](https://github.com/OpenDDS/OpenDDS/pull/5369))
  It now logs a warning and allocates from the heap instead.
- For sequences of arrays in types generated with [`opendds_idl -Lspcpp`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Lspcpp) (Safety Profile C++ mapping), `==` and `!=` now compare array elements instead of array addresses. ([PR #5372](https://github.com/OpenDDS/OpenDDS/pull/5372))
  Previously two distinct non-empty sequences of arrays never compared equal.
- Sequences of strings in the same mapping now compare string contents instead of string addresses. ([PR #5372](https://github.com/OpenDDS/OpenDDS/pull/5372))
- For sequences of strings in types generated with [`opendds_idl -Lface`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Lface) (FACE C++ mapping), `==` and `!=` no longer crash when an element is null. ([PR #5372](https://github.com/OpenDDS/OpenDDS/pull/5372))
  Sequences of arrays with a dimension of about 900 or more elements in this mapping now compile when `==` or `!=` is used.
- Default constructors of unions generated by `opendds_idl` for the FACE and Safety Profile C++ mappings no longer use `memset` on the whole object, which clang 20 and later flag with `-Wnontrivial-memcall`. ([PR #5374](https://github.com/OpenDDS/OpenDDS/pull/5374))
- Copy constructors of these unions now zero the union storage when the discriminator selects no member, instead of leaving it uninitialized. ([PR #5374](https://github.com/OpenDDS/OpenDDS/pull/5374))
- `DynamicData` now keeps the full IEEE 754 binary128 precision of `float128` values that are read from samples or set from JSON, even where `long double` has less precision, such as on x86-64 Linux and Windows. ([PR #5375](https://github.com/OpenDDS/OpenDDS/pull/5375))
  Values passed through the `long double` APIs, such as `get_float128_value`, `set_float128_value`, and `set_float128_values`, still have the precision of `long double`.
- Fixed member lifetime in unions generated for the IDL-to-C++11 mapping: ([PR #5376](https://github.com/OpenDDS/OpenDDS/pull/5376))
  - The selected member is now value-initialized, so a default-constructed union no longer holds an indeterminate primitive value.
    Enum members start as the first enumerator, as they do in structs.
  - Setting a member from its own current value (for example `u.val(u.val())`) no longer empties it.
  - The previously active member is no longer leaked when a member is set again, when `_d()` is used before a modifier, or when a union is assigned from one with the same member or no active member.
  - `_d()` with a value that selects a different member no longer leaves the union in an invalid state.
    The IDL-to-C++11 mapping doesn't allow this, so use the member's modifier to change members.
- The multicast transport's reliable sessions now drop malformed NAK and NAKACK control messages instead of acting on partially read values. ([PR #5378](https://github.com/OpenDDS/OpenDDS/pull/5378))
- The `==` operator that `opendds_idl` generates for unions now returns true when both unions have the same discriminator and that discriminator selects no member. ([PR #5380](https://github.com/OpenDDS/OpenDDS/pull/5380))
  It previously returned false, so a union like that wasn't even equal to itself.
  This is a behavior change that applications comparing these unions might notice.
  It affects the FACE and Safety Profile mappings, and the C++11 and classic IDL-to-C++ mappings when [`opendds_idl -Gequality`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Gequality) is used.
- The shared memory transport now rejects a remote locator blob that doesn't contain the host name terminator instead of reading past the end of it. ([PR #5381](https://github.com/OpenDDS/OpenDDS/pull/5381))
- Endpoint discovery now includes the number of dependent types and up to 32 dependent type identifiers in each endpoint's `TypeInformation`. ([PR #5382](https://github.com/OpenDDS/OpenDDS/pull/5382))
  Peers can then get all the `TypeObject`s of a topic type with one TypeLookup request.
- TypeLookup replies sent to other participants are now ignored with a debug-level log message instead of a warning and an error. ([PR #5382](https://github.com/OpenDDS/OpenDDS/pull/5382))
- Fixed [opendds_idl](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#opendds-idl) ordering the types of a recursive type's strongly connected component by member IDs instead of member names, as DDS-XTypes requires. ([PR #5383](https://github.com/OpenDDS/OpenDDS/pull/5383))
  This changes the `TypeIdentifier`s of a recursive type if a struct or union in the cycle has two or more anonymous sequence, array, or map members in the cycle, and sorting their names gives a different order than sorting their member IDs as decimal strings.
  Such types don't match the same types built with earlier releases.
- Fixed [opendds_idl](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#opendds-idl) giving a name to an anonymous array in the complete `TypeObject` of a recursive type. ([PR #5383](https://github.com/OpenDDS/OpenDDS/pull/5383))
  This only changes the complete `TypeIdentifier` of such types, so matching with earlier releases is unaffected.
- The Wireshark dissector no longer reads past the end of its UTF-16 conversion buffer when dissecting a wide string. ([PR #5384](https://github.com/OpenDDS/OpenDDS/pull/5384))
- Partition names and content filter `like` patterns now match as POSIX `fnmatch()` does, using OpenDDS's own implementation instead of `ACE::wild_match()`. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
  This fixes `*` followed by more of the pattern, reversed ranges, `\` inside brackets, and ranges that end at character 127, and adds `^` negation and classes like `[[:digit:]]`.
  See [Fnmatch Expressions](https://opendds.readthedocs.io/en/v3.35.0/devguide/annex.html#fnmatch-exprs).
- A partition name with a `[` that isn't part of a bracket expression is no longer treated as a pattern. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
  A partition name with an escaped `\` followed by a wildcard, such as `a\\*`, is now treated as a pattern.
- In content filter `like` patterns, `[^...]`, `[[:class:]]`, `[.c.]` and `[=c=]` now have their `fnmatch()` meanings. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
- RtpsRelay
  - The RtpsRelay now matches partitions the same way OpenDDS does. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
    Before, it disagreed on some patterns, such as `[a-]`, a `*` at the end of a pattern could also match names stored before it, and a partition with a range ending at character 127 made it stop responding.
  - Looking up a partition in the RtpsRelay no longer takes exponential time when partition patterns have many `*`, and is faster in common cases. ([PR #5385](https://github.com/OpenDDS/OpenDDS/pull/5385))
- Fixed code generated by [opendds_idl](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#opendds-idl) for unions without a `default` label whose case labels cover all but one value of the discriminator type, such as a `char` union with 255 case labels. ([PR #5395](https://github.com/OpenDDS/OpenDDS/pull/5395))
  The remaining value is now treated as the implicit default, so these unions have a `_default()` method.
  Before, serialization and [`opendds_idl -Gequality`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Gequality) `==` didn't return a value when the discriminator had that value.
- Fixed unions over `char` or `int8` with more than 127 case labels in the IDL-to-C++11, FACE, and Safety Profile mappings. ([PR #5395](https://github.com/OpenDDS/OpenDDS/pull/5395))
  `_default()` and the IDL-to-C++11 default constructor could set a discriminator value that has a case label, and the generated code didn't compile if the union had a `default` label.
- [opendds_idl](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#opendds-idl) now reports an error for a union over an 8-bit type that has a `default` label when every discriminator value has a case label. ([PR #5395](https://github.com/OpenDDS/OpenDDS/pull/5395))
- Fixed compiler warnings in code generated for unions over `uint8` whose default discriminator value is 128 or more. ([PR #5395](https://github.com/OpenDDS/OpenDDS/pull/5395))
- Fixed a participant on Linux not using a network interface that was administratively down when the participant started, once the interface came up. ([PR #5407](https://github.com/OpenDDS/OpenDDS/pull/5407))
- In structs generated with [`opendds_idl -Lface`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Lface) (FACE C++ mapping), comparing string members or string array elements no longer crashes when one string is null. ([PR #5408](https://github.com/OpenDDS/OpenDDS/pull/5408))
- Fixed the `rtps_udp`, `udp`, and `multicast` transports so they keep receiving on a socket after it receives an empty datagram. ([PR #5410](https://github.com/OpenDDS/OpenDDS/pull/5410))
- With the IDL-to-C++11 mapping, a sample that doesn't have an `@optional` member used in a content filter, query condition, or multitopic expression now doesn't match it. ([PR #5414](https://github.com/OpenDDS/OpenDDS/pull/5414))
  Before, the evaluation threw an exception: `write`, `read_w_condition`, `take_w_condition`, and `get_trigger_value` threw it to the application, and a data reader receiving the sample terminated the process.
  `AND` and `OR` still only evaluate their right side if needed, so the result can depend on the order: for a sample with `b` equal to 20 and no `a`, `b = 20 OR a = 3` matches, but `a = 3 OR b = 20` and `NOT (a = 3)` don't.
- A content filter or query condition that can't be evaluated on a sample, like one that uses a field name that doesn't exist, now doesn't match it instead of throwing, and logs a warning the first time. ([PR #5414](https://github.com/OpenDDS/OpenDDS/pull/5414))
- For unions generated with [`opendds_idl -Lface`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Lface) (FACE C++ mapping) or [`opendds_idl -Lspcpp`](https://opendds.readthedocs.io/en/v3.35.0/devguide/opendds_idl.html#cmdoption-opendds_idl-Lspcpp) (Safety Profile C++ mapping), `==` and `!=` now compare array members element by element. ([PR #5421](https://github.com/OpenDDS/OpenDDS/pull/5421))
  Previously two unions with an array selected never compared equal.
  With `-Lspcpp`, arrays that contain strings directly or in struct members still compare unequal ([Issue #5398](https://github.com/OpenDDS/OpenDDS/issues/5398)).
- In unions generated for the same mappings, comparing string members no longer crashes when a string is null. ([PR #5421](https://github.com/OpenDDS/OpenDDS/pull/5421))

### Documentation

- Documented how OpenDDS chooses network addresses, including FQDN fallback and IPv6, in [Network Addresses, Hostnames, and IPv6](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#config-network-addresses). ([PR #5257](https://github.com/OpenDDS/OpenDDS/pull/5257))
- Documented the limitations of XCDR1 compared to XCDR2 in [XCDR1 Support](https://opendds.readthedocs.io/en/v3.35.0/devguide/xtypes.html#xtypes-xcdr1-support) and recommended using XCDR2 whenever all peers support it. ([PR #5306](https://github.com/OpenDDS/OpenDDS/pull/5306))
- Added a warning to [metadata_protection_kind](https://opendds.readthedocs.io/en/v3.35.0/devguide/dds_security.html#dds-security-metadata-protection-kind) that topics with neither metadata nor RTPS protection have no protection against replayed or forged RTPS SubMessages. ([PR #5341](https://github.com/OpenDDS/OpenDDS/pull/5341))
- Documented that the RtpsRelay's Relay Domain doesn't use DDS Security, and that it and the relays' horizontal ports must be isolated from clients and the public Internet. ([PR #5341](https://github.com/OpenDDS/OpenDDS/pull/5341))
  See [Deployment Considerations](https://opendds.readthedocs.io/en/v3.35.0/devguide/internet_enabled_rtps.html#internet-enabled-rtps-deployment-considerations).
- Documented that the [DCPS Information Repository](https://opendds.readthedocs.io/en/v3.35.0/devguide/the_dcps_information_repository.html#inforepo) and the transports other than `rtps_udp` don't support DDS Security and must only be used on trusted networks. ([PR #5341](https://github.com/OpenDDS/OpenDDS/pull/5341))
- Documented in [Listeners](https://opendds.readthedocs.io/en/v3.35.0/devguide/conditions_and_listeners.html#conditions-and-listeners-listeners) that listener operations can still be called or running after a listener is replaced or its entity is deleted, and that listeners must not be deleted directly. ([PR #5341](https://github.com/OpenDDS/OpenDDS/pull/5341))

### Notes

- Some changes in this release affect communication with earlier OpenDDS releases; see the backwards compatibility notes for:
  - Type assignability rules, including with the default `TypeConsistencyEnforcementQosPolicy` ([PR #5238](https://github.com/OpenDDS/OpenDDS/pull/5238)).
  - Enabling [`[rtps_discovery] UseRtpsDurationFraction`](https://opendds.readthedocs.io/en/v3.35.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-UseRtpsDurationFraction) ([PR #5256](https://github.com/OpenDDS/OpenDDS/pull/5256)).
  - `TypeConsistencyEnforcementQosPolicy` kind values ([PR #5299](https://github.com/OpenDDS/OpenDDS/pull/5299)), and union member IDs and type hashes ([PR #5300](https://github.com/OpenDDS/OpenDDS/pull/5300)).
  - XCDR1 `@appendable` padding ([PR #5306](https://github.com/OpenDDS/OpenDDS/pull/5306)).
  - `long double` values on x87 platforms ([PR #5311](https://github.com/OpenDDS/OpenDDS/pull/5311)).
  - The default multicast transport port ([PR #5354](https://github.com/OpenDDS/OpenDDS/pull/5354)).
- Application code should use a union member's modifier to change the active member, not the `_d()` modifier. ([PR #5301](https://github.com/OpenDDS/OpenDDS/pull/5301))
  The IDL-to-C++ mappings only allow `_d()` to select a different discriminator value for the member that's already active.
  Code that calls `_d()` to switch members, for example `u._d(2); u.member(value);`, can crash with newer versions of tao_idl.
- Docker images are published for releases again; none were published after 3.31.0. ([PR #5366](https://github.com/OpenDDS/OpenDDS/pull/5366))
  Release images are tagged `vX.Y.Z`, for example `v3.35.0`.
  See [Docker](https://opendds.readthedocs.io/en/v3.35.0/devguide/quickstart/docker.html).
- Releases now have `vX`, `vX.Y`, and `vX.Y-dev` branches. ([PR #5366](https://github.com/OpenDDS/OpenDDS/pull/5366))
  See [Tags and Branches](https://opendds.readthedocs.io/en/v3.35.0/internal/release.html#release-tags-branches).

## Version 3.34.0 of OpenDDS

Released 2026-05-21

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/v3.34.0).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/v3.34.0).

### Additions

- RtpsRelay
  - Additional parameters can be changed at runtime. See [RtpsRelayControl](https://opendds.readthedocs.io/en/v3.34.0/devguide/internet_enabled_rtps.html#internet-enabled-rtps-rtps-relay-control) for details. ([PR #5130](https://github.com/OpenDDS/OpenDDS/pull/5130), [PR #5111](https://github.com/OpenDDS/OpenDDS/pull/5111))
  - A list of partitions can be specified to be denied by the RtpsRelay instance using the new RelayDeniedPartitions topic. ([PR #5135](https://github.com/OpenDDS/OpenDDS/pull/5135))
    - A new option `-DeniedPartitionsTimeout` is added to specify the denial duration.
- Added a '--profiling' flag to the configure script to enable common flags used during profiling (gcc / clang) ([PR #5169](https://github.com/OpenDDS/OpenDDS/pull/5169))
  - This enables some optimization ('-O3') but also includes debuging info ('-ggdb') and protects frame pointers ('-fno-omit-frame-pointer')
    in order to help in generating clean stack traces for profilers and other utilities which examine the call stack.
- Added callbacks for when an OpenDDS thread starts and finishes to control thread behavior. ([PR #5171](https://github.com/OpenDDS/OpenDDS/pull/5171))
  - For example on Linux, using  to set which CPU core the thread runs on.
  - See `set_thread_status_listener` in [`dds/DCPS/Service_Participant.h`](https://github.com/OpenDDS/OpenDDS/blob/v3.34.0/dds/DCPS/Service_Participant.h) and `ThreadStatusListener` in [`dds/DCPS/ThreadStatusManager.h`](https://github.com/OpenDDS/OpenDDS/blob/v3.34.0/dds/DCPS/ThreadStatusManager.h) for details.
- As an optimization, all IDL mappings will now try to avoid zero-initializing memory of sequences of primitive types (ints, floats, etc) while deserializing a sample. ([PR #5173](https://github.com/OpenDDS/OpenDDS/pull/5173))
  - IDL-to-C++11 will require additional opt-in using [@OpenDDS::no_init_before_deserialize](https://opendds.readthedocs.io/en/v3.34.0/devguide/opendds_idl.html#opendds-idl-opendds-no-init-before-deserialize).
- Added `DCPSEventDispatcherThreads` and transport `event_dispatcher_threads` runtime-configuration options to control `EventDispatcher` thread counts. ([PR #5208](https://github.com/OpenDDS/OpenDDS/pull/5208))
  Setting transport `event_dispatcher_threads=0` reuses the global dispatcher instead of creating a transport-local dispatcher.
- Added [`[transport] send_buffer_size (tcp)`](https://opendds.readthedocs.io/en/v3.34.0/devguide/run_time_configuration.html#cfg-prop-transport-tcp-send_buffer_size) and ([PR #5215](https://github.com/OpenDDS/OpenDDS/pull/5215))
  [`[transport] rcv_buffer_size (tcp)`](https://opendds.readthedocs.io/en/v3.34.0/devguide/run_time_configuration.html#cfg-prop-transport-tcp-rcv_buffer_size). By default, the TCP transport
  now leaves socket buffer sizing to the platform unless these are set to
  positive values.

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 6/TAO 2 from 6.5.23 to [6.5.24](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-6_5_24).
  - Updated ACE 8/TAO 4 from 8.0.5 to [8.0.6](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_6).
- CMake
  - When building OpenDDS with CMake, the default ACE_TAO version is now ACE 8 / TAO 4. ([PR #5093](https://github.com/OpenDDS/OpenDDS/pull/5093), [PR #5029](https://github.com/OpenDDS/OpenDDS/pull/5029))
  - Replace CMAKE_VS_PLATFORM_TOOLSET_HOST_ARCHITECTURE with CMAKE_VS_PLATFORM_NAME to fit cross-compile scenario on Windows. ([PR #5157](https://github.com/OpenDDS/OpenDDS/pull/5157))

### Removals

- RtpsRelay
  - RtpsRelay option `-LogParticipantStatistics` is removed as it is unused ([PR #5109](https://github.com/OpenDDS/OpenDDS/pull/5109))

### Fixes

- Increase netlink receive buffer size. ([PR #5142](https://github.com/OpenDDS/OpenDDS/pull/5142))
  - Recommended netlink receive [buffer size](https://www.kernel.org/doc/html/latest/userspace-api/netlink/intro.html#buffer-sizing) is 32kB.
    Buffer size smaller than 8kB may lead to unexpected truncation of received data.
- As a network performance improvement: Free up Reactor threads for network reads by moving the majority of maintenance and response tasks and jobs off Reactor threads and onto matching EventDispatcher threads. ([PR #5160](https://github.com/OpenDDS/OpenDDS/pull/5160))
- `ThreadStatusManager` now contains multiple slots for storing thread statuses, each has its own lock. ([PR #5172](https://github.com/OpenDDS/OpenDDS/pull/5172))
  Only threads assigned to the same slot contend with each other for the slot's lock.
- Fixed a null pointer dereference which could occur when deserializing `DynamicData` samples from a participant being removed. ([PR #5176](https://github.com/OpenDDS/OpenDDS/pull/5176))
- Fix issues related to transport instance lookup and shared local addresses between transport instances which were sometimes causing incorrect locator values to be used in participant and endpoint announcements and causing connectivity issues. These issues primarily impact configurations which make use of discovery and transport configuration templates. ([PR #5189](https://github.com/OpenDDS/OpenDDS/pull/5189))

## Version 3.33.0 of OpenDDS

Released 2025-08-01

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/v3.33.0).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/v3.33.0).

### Additions

- IDL Maps are now supported by `opendds_idl`. ([PR #4999](https://github.com/OpenDDS/OpenDDS/pull/4999))
  - We would like to thank [tmayoff](https://github.com/tmayoff) for contributing much of the work needed for this.
  - Usage example:
    ```omg-idl
    @nested
    struct Item {
      string desc_name;
      uint32 count;
    };

    @topic
    struct Inventory {
      map<string, Item> items;
    };
    ```
  - They map to C++ `std::map` in both the classic IDL-to-C++ and IDL-to-C++11 mappings.
  - See [IDL Compliance](https://opendds.readthedocs.io/en/v3.33.0/devguide/introduction.html#introduction-idl-compliance) for known limitations.
- RtpsRelay
  - Output from [`RtpsRelay -LogRelayStatistics`](https://opendds.readthedocs.io/en/v3.33.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogRelayStatistics) / [`RtpsRelay -PublishRelayStatistics`](https://opendds.readthedocs.io/en/v3.33.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-PublishRelayStatistics) includes extended RtpsRelay statistics ([PR #4972](https://github.com/OpenDDS/OpenDDS/pull/4972), [PR #5006](https://github.com/OpenDDS/OpenDDS/pull/5006))
  - Output from [`RtpsRelay -LogRelayStatistics`](https://opendds.readthedocs.io/en/v3.33.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogRelayStatistics) / [`RtpsRelay -PublishRelayStatistics`](https://opendds.readthedocs.io/en/v3.33.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-PublishRelayStatistics) includes internal OpenDDS statistics ([PR #5000](https://github.com/OpenDDS/OpenDDS/pull/5000), [PR #5006](https://github.com/OpenDDS/OpenDDS/pull/5006), [PR #4990](https://github.com/OpenDDS/OpenDDS/pull/4990), [PR #5023](https://github.com/OpenDDS/OpenDDS/pull/5023))
  - RtpsRelay no longer needs to store and replay SPDP messages ([PR #5017](https://github.com/OpenDDS/OpenDDS/pull/5017), [PR #5020](https://github.com/OpenDDS/OpenDDS/pull/5020))
  - The OpenDDSInternalThread built-in topic has additional detail fields which may be populated by internal threads. ([PR #5026](https://github.com/OpenDDS/OpenDDS/pull/5026))
    - The RtpsRelay's event handling threads make use of this feature.
  - RtpsRelay expiration/deactivation is now done by separate timer events instead of during input handling ([PR #5032](https://github.com/OpenDDS/OpenDDS/pull/5032))
  - [`RtpsRelay -DrainInterval`](https://opendds.readthedocs.io/en/v3.33.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-DrainInterval) can drain clients to implement a controlled shutdown ([PR #5063](https://github.com/OpenDDS/OpenDDS/pull/5063))
- Added [`[rtps_discovery] IgnoredSpdpUserTags`](https://opendds.readthedocs.io/en/v3.33.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-IgnoredSpdpUserTags). ([PR #5046](https://github.com/OpenDDS/OpenDDS/pull/5046))
- When DDS Security is configured to require authentication and an incoming SPDP message has a different Identity CA, authentication is not attempted. ([PR #5046](https://github.com/OpenDDS/OpenDDS/pull/5046))

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 6/TAO 2 from 6.5.21 to [6.5.22](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-6_5_22).
  - Updated ACE 8/TAO 4 from 8.0.3 to [8.0.4](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_4).
- CMake
  - [`opendds_target_sources`](https://opendds.readthedocs.io/en/v3.33.0/devguide/building/cmake.html#cmake-func-opendds_target_sources) now has a FOLDER argument which sets the CMake FOLDER property on generated targets. ([PR #5009](https://github.com/OpenDDS/OpenDDS/pull/5009))
  - Fixed accidental use of RapidJSON's `CMakeLists.txt` file when building OpenDDS with CMake. ([PR #5054](https://github.com/OpenDDS/OpenDDS/pull/5054))
    This caused issues such as forcing the `CMAKE_CXX_STANDARD` to C++11 and breaking the ACE C++ standard detection code.
  - Fixed configure issue with Xerces from vcpkg when building OpenDDS with CMake. ([PR #5054](https://github.com/OpenDDS/OpenDDS/pull/5054))
- The configure script detects the C++ standard supported by the Android NDK compiler ([PR #5057](https://github.com/OpenDDS/OpenDDS/pull/5057), [PR #5052](https://github.com/OpenDDS/OpenDDS/pull/5052))

### Fixes

- Reset heartbeat fallback when the sequence number advances. ([PR #5048](https://github.com/OpenDDS/OpenDDS/pull/5048))

## Version 3.32.0 of OpenDDS

Released 2025-05-06

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/v3.32.0).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/v3.32.0).

### Additions

- Added [`RtpsRelay -LogUtilizationChanges`](https://opendds.readthedocs.io/en/v3.32.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogUtilizationChanges) to RtpsRelay options ([PR #4890](https://github.com/OpenDDS/OpenDDS/pull/4890))
- Added [`opendds_idl --append-typeobjects`](https://opendds.readthedocs.io/en/v3.32.0/devguide/opendds_idl.html#cmdoption-opendds_idl-append-typeobjects) to opendds_idl options.  It can be used to write XTypes Type Objects to a separate output file in addition to normal code generation. ([PR #4898](https://github.com/OpenDDS/OpenDDS/pull/4898))
- Added [`RtpsRelay -SynchronousOutput`](https://opendds.readthedocs.io/en/v3.32.0/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-SynchronousOutput) option to RtpsRelay. ([PR #4928](https://github.com/OpenDDS/OpenDDS/pull/4928))
- The TypeLookupService now has support for strongly connected components (recursive types). ([PR #4940](https://github.com/OpenDDS/OpenDDS/pull/4940))

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 8/TAO 4 from 8.0.2 to [8.0.3](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_3).
- CMake
  - [`opendds_target_sources`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-opendds_target_sources)
    - Added support for using the same IDL files in different targets with different options. ([PR #4962](https://github.com/OpenDDS/OpenDDS/pull/4962))
    - It will not automatically generate an export header when all IDL files are scoped `PRIVATE` unless [`opendds_target_sources(ALWAYS_GENERATE_LIB_EXPORT_HEADER)`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-arg-opendds_target_sources-ALWAYS_GENERATE_LIB_EXPORT_HEADER) is set to `TRUE`. ([PR #4962](https://github.com/OpenDDS/OpenDDS/pull/4962))
    - It will not export symbols in code generated from `PRIVATE` IDL files. ([PR #4962](https://github.com/OpenDDS/OpenDDS/pull/4962))
    - Added support for the [codegen](https://cmake.org/cmake/help/latest/policy/CMP0171.html) target (CMake 3.31 or later) to build and run IDL compilers on targets with IDL. ([PR #4962](https://github.com/OpenDDS/OpenDDS/pull/4962))
    - [`opendds_target_sources(USE_EXPORT)`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-arg-opendds_target_sources-USE_EXPORT) will now pass on its arguments to [`opendds_export_header(EXISTING)`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-arg-opendds_export_header-EXISTING). ([PR #4964](https://github.com/OpenDDS/OpenDDS/pull/4964))
  - Fixes and improvements for [`opendds_export_header`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-opendds_export_header): ([PR #4954](https://github.com/OpenDDS/OpenDDS/pull/4954))
    - `opendds_export_header` now allows specifying an existing export header and gives control over what names are used.
    - `opendds_export_header` and [`opendds_target_sources`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-opendds_target_sources) now set symbol visibility to hidden using [CXX_VISIBILITY_PRESET](https://cmake.org/cmake/help/latest/prop_tgt/LANG_VISIBILITY_PRESET.html) and [VISIBILITY_INLINES_HIDDEN](https://cmake.org/cmake/help/latest/prop_tgt/VISIBILITY_INLINES_HIDDEN.html) on platforms where this applies.
    - Fixed Visual Studio failing because of inconsistent linkage of exported symbols when linking between a DLL and a static library.
  - Fixed [issue with building iShapes demo with CMake](https://github.com/OpenDDS/OpenDDS/issues/4849). ([PR #4884](https://github.com/OpenDDS/OpenDDS/pull/4884))
  - Improved C++ standard detection in CMake. ([PR #4884](https://github.com/OpenDDS/OpenDDS/pull/4884))
  - Added [`opendds_bigobj`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-func-opendds_bigobj) to set `/bigobj` on targets that need it on Windows. ([PR #4954](https://github.com/OpenDDS/OpenDDS/pull/4954))
  - When using CMake 4, fixed relative path issues when working within a symlinked directory, including a warning about [CMP0177](https://cmake.org/cmake/help/latest/policy/CMP0177.html). ([PR #4959](https://github.com/OpenDDS/OpenDDS/pull/4959))
  - Fixed [issue with CMake being unable to find RapidJSON](https://github.com/OpenDDS/OpenDDS/issues/4905) after installing OpenDDS. ([PR #4973](https://github.com/OpenDDS/OpenDDS/pull/4973))
  - Fixed reconfigured cross-compiled builds trying to use `TRUE` as the path to host tools. ([PR #4986](https://github.com/OpenDDS/OpenDDS/pull/4986))
  - Building OpenDDS with CMake
    - The [Shapes Demo](https://opendds.readthedocs.io/en/v3.32.0/devguide/shapes.html#shapes-demo) will now be built when [Building OpenDDS Using CMake](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/index.html#cmake-building) and [`OPENDDS_QT`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-var-OPENDDS_QT) is set to `TRUE`. ([PR #4884](https://github.com/OpenDDS/OpenDDS/pull/4884))
    - Improved support for using Xerces 3.3.0 when building OpenDDS using CMake. ([PR #4926](https://github.com/OpenDDS/OpenDDS/pull/4926))
    - GoogleTest will no longer be installed if it was built as part of the OpenDDS tests. ([PR #4973](https://github.com/OpenDDS/OpenDDS/pull/4973))
    - Added [`OPENDDS_INSTALL_RAPIDJSON`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/index.html#cmake-var-OPENDDS_INSTALL_RAPIDJSON) to disable installing RapidJSON automatically. ([PR #4973](https://github.com/OpenDDS/OpenDDS/pull/4973))
    - [`OPENDDS_ACE`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-var-OPENDDS_ACE) and [`OPENDDS_TAO`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/cmake.html#cmake-var-OPENDDS_TAO) can now be overrode after OpenDDS is installed. ([PR #4973](https://github.com/OpenDDS/OpenDDS/pull/4973))
    - Fixed [`OPENDDS_COMPILE_WARNINGS=ERROR`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/index.html#cmake-var-OPENDDS_COMPILE_WARNINGS), which didn't work before. ([PR #4986](https://github.com/OpenDDS/OpenDDS/pull/4986))
- Updated GoogleTest to be compatible with CMake 4. ([PR #4959](https://github.com/OpenDDS/OpenDDS/pull/4959))
- OpenDDS's use of `std::optional` or an emulation is determined by the configuration file ([PR #4976](https://github.com/OpenDDS/OpenDDS/pull/4976))
  - See `OPENDDS_CONFIG_STD_OPTIONAL` in `dds/OpenDDSConfig.h`
  - Default is to use `std::optional` on compilers that support it
  - See configure script's `--no-std-optional` or CMake's [`OPENDDS_STD_OPTIONAL`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/index.html#cmake-var-OPENDDS_STD_OPTIONAL)
- New configure script option: `--[no-]static-runtime` ([PR #4977](https://github.com/OpenDDS/OpenDDS/pull/4977), [PR #4983](https://github.com/OpenDDS/OpenDDS/pull/4983))

### Fixes

- Added `RTPS_HARVEST_THREAD_STATUS` property to select the participant that harvests thread status. ([PR #4887](https://github.com/OpenDDS/OpenDDS/pull/4887))
  - This addresses erroneous results from multiple participants harvesting thread status.
  - See [OpenDDSInternalThread Topic](https://opendds.readthedocs.io/en/v3.32.0/devguide/built_in_topics.html#built-in-topics-openddsinternalthread-topic) for usage.
- Signal the thread monitor in RtpsRelay listeners to avoid thread monitor timeouts. ([PR #4900](https://github.com/OpenDDS/OpenDDS/pull/4900))
- Introduced a time separation when processed expired discovered participants with RtpsDiscovery. ([PR #4908](https://github.com/OpenDDS/OpenDDS/pull/4908))
  - See [`[rtps_discovery] MinimumCleanupSeparation`](https://opendds.readthedocs.io/en/v3.32.0/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-MinimumCleanupSeparation).

### Documentation

- Fixed minor typo in documentation of [DOC Group ACE 6.5.21/TAO 2.5.21](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/dependencies.html#ace6tao2) option of [`OPENDDS_ACE_TAO_KIND`](https://opendds.readthedocs.io/en/v3.32.0/devguide/building/index.html#cmake-var-OPENDDS_ACE_TAO_KIND). ([PR #4884](https://github.com/OpenDDS/OpenDDS/pull/4884))

## Version 3.31.0 of OpenDDS

Released 2025-01-29

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/v3.31.0).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/v3.31.0).

### Additions

- Improve `--boottime` timers to not use a file descriptor per timer. ([PR #4835](https://github.com/OpenDDS/OpenDDS/pull/4835), [PR #4871](https://github.com/OpenDDS/OpenDDS/pull/4871))

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 8/TAO 4 from 8.0.1 to [8.0.2](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_2).
- CMake
  - Fixed an issue [where OpenDDS won’t build ACE/TAO with Visual Studio 2015](https://github.com/OpenDDS/OpenDDS/issues/4842). ([PR #4843](https://github.com/OpenDDS/OpenDDS/pull/4843))

### Fixes

- Updated ThreadStatusManager for iterative event handling ([PR #4830](https://github.com/OpenDDS/OpenDDS/pull/4830))
- Fix periodic timers with `--boottime` so that the initial delay is honored. ([PR #4835](https://github.com/OpenDDS/OpenDDS/pull/4835), [PR #4871](https://github.com/OpenDDS/OpenDDS/pull/4871))

### Notes

- Releases will now use a [new git tagging and branching strategy](https://github.com/OpenDDS/OpenDDS/issues/4761).
  - Previously releases were tagged as either `DDS-X.Y` or `DDS-X.Y.Z`.
    Release tags from now on will also be tagged as `vX.Y.Z`.
    Any future OpenDDS 3 releases will be tagged both ways, while OpenDDS 4 releases will only be tagged in the new way.
  - New branches can now be used for following specific release series.
    For example v3 will always be updated to the latest 3 release and `v3.31` will be used for any future 3.31 releases.

## Version 3.30.0 of OpenDDS

Released 2024-10-11

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.30).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.30).

### Additions

- Added [`RtpsRelay -AdmissionMaxParticipantsRange`](https://opendds.readthedocs.io/en/dds-3.30/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AdmissionMaxParticipantsRange) to RtpsRelay options ([PR #4774](https://github.com/OpenDDS/OpenDDS/pull/4774))
  - This option provides another mechanism for detecting load on each RtpsRelay instance
- Improved RelayThreadMonitor error reporting ([PR #4778](https://github.com/OpenDDS/OpenDDS/pull/4778))
  - All threads that have missed the deadline are reported before the process dies. These log messages include the timestamp of the most recent update for each thread that has missed the deadline.
- Embedded a [GDB extension](https://github.com/OpenDDS/OpenDDS/blob/DDS-3.30/tools/scripts/gdbext.py) in `libOpenDDS_Dcps` to help make debugging OpenDDS in GDB a bit easier. ([PR #4791](https://github.com/OpenDDS/OpenDDS/pull/4791), [PR #4727](https://github.com/OpenDDS/OpenDDS/pull/4727))
- Use a configurable thread pool for the RtpsRelay event handlers ([PR #4808](https://github.com/OpenDDS/OpenDDS/pull/4808))
  - See [`RtpsRelay -HandlerThreads`](https://opendds.readthedocs.io/en/dds-3.30/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-HandlerThreads)

### Platform Support and Dependencies

- ACE/TAO
  - Updated ACE 8/TAO 4 from 8.0.0 to [8.0.1](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_1).
- CMake
  - Fixed issues using OpenDDS as a subproject with `add_subdirectory`. ([PR #4795](https://github.com/OpenDDS/OpenDDS/pull/4795))

### Fixes

- Fixed cross-compiled builds using Java ([PR #4763](https://github.com/OpenDDS/OpenDDS/pull/4763))
- Fixed a memory leak in the address caches used by the RTPS/UDP transport. ([PR #4772](https://github.com/OpenDDS/OpenDDS/pull/4772))
- Corrected implementation of [`RtpsRelay -AdmissionControlQueueSize`](https://opendds.readthedocs.io/en/dds-3.30/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AdmissionControlQueueSize) and [`RtpsRelay -AdmissionControlQueueDuration`](https://opendds.readthedocs.io/en/dds-3.30/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AdmissionControlQueueDuration) ([PR #4783](https://github.com/OpenDDS/OpenDDS/pull/4783))
- Fix cleanup of pending associations in the RTPS/UDP transport. ([PR #4785](https://github.com/OpenDDS/OpenDDS/pull/4785))
- Change the tag type separator in `opendds_idl` to allow underscores in identifiers. ([PR #4800](https://github.com/OpenDDS/OpenDDS/pull/4800))
- Change “reallocating primary receive buffer” to transport debug logging level 3 ([PR #4810](https://github.com/OpenDDS/OpenDDS/pull/4810))

### Documentation

- Documented the [`bit_autopurge_nowriter_samples_delay`](https://opendds.readthedocs.io/en/dds-3.30/devguide/run_time_configuration.html#cfg-prop-common-bit_autopurge_nowriter_samples_delay) and [`bit_autopurge_disposed_samples_delay`](https://opendds.readthedocs.io/en/dds-3.30/devguide/run_time_configuration.html#cfg-prop-common-bit_autopurge_disposed_samples_delay) configuration properties. ([PR #4816](https://github.com/OpenDDS/OpenDDS/pull/4816))

## Version 3.29.1 of OpenDDS

Released 2024-07-31

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.29.1).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.29.1).

### Fixes

- Fixed code generation for fixed-size structs in Java that caused compilation errors. ([PR #4752](https://github.com/OpenDDS/OpenDDS/pull/4752))

## Version 3.29.0 of OpenDDS

Released 2024-07-26

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.29).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.29).

### Additions

- Added support for the [@optional](https://opendds.readthedocs.io/en/dds-3.29/devguide/xtypes.html#xtypes-optional) IDL annotation for the IDL-to-C++11 mapping. `@optional` maps to either `std::optional` or a similar custom implementation in the generated code. ([PR #4364](https://github.com/OpenDDS/OpenDDS/pull/4364))
- Implemented the `create_sample`, `create_sample_rc`, `create_dynamic_sample`, and `create_dynamic_sample_rc` methods on `TypeSupport` to convert samples to and from `DynamicData`. ([PR #4373](https://github.com/OpenDDS/OpenDDS/pull/4373))
  - Also documented the existing `DynamicDataAdapter` class for wrapping IDL-generated types in a `DynamicData`.
  - See [DynamicData and IDL-Generated Types](https://opendds.readthedocs.io/en/dds-3.29/devguide/xtypes.html#xtypes-dynamicdata-and-idl-generated-types) for details.
- Samples from DynamicDataReaders can be modified and passed to DynamicDataWriters. ([PR #4609](https://github.com/OpenDDS/OpenDDS/pull/4609))
- Added config properties to give more control over what UDP ports RTPS uses: ([PR #4655](https://github.com/OpenDDS/OpenDDS/pull/4655))
  - For RTPS Discovery:
    - Added [`[rtps_discovery] SedpPortMode=probe`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-val-rtps_discovery-SedpPortMode-probe), which will use ports similar to how the RTPS specification defines them.
      This uses the existing port parameter properties for SPDP and a new one, [`[rtps_discovery] DY`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-DY).
    - Added [`[rtps_discovery] SpdpPortMode`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SpdpPortMode) as an alias to the now deprecated [`[rtps_discovery] SpdpRequestRandomPort`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SpdpRequestRandomPort).
    - Added [`[rtps_discovery] SpdpMulticastAddress`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SpdpMulticastAddress), [`[rtps_discovery] Ipv6SpdpMulticastAddress`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-Ipv6SpdpMulticastAddress), [`[rtps_discovery] SedpMulticastAddress`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SedpMulticastAddress), and [`[rtps_discovery] Ipv6SedpMulticastAddress`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-Ipv6SedpMulticastAddress) to set the multicast addresses and ports separately on SPDP and SEDP.
    - See [here](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#config-ports-used-by-rtps-disc) for the full overview of port usage.
  - For RTPS/UDP Transport:
    - Added [`[transport] PortMode=probe (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-val-transport-rtps_udp-PortMode-probe), which will use ports exactly as the RTPS specification defines them.
      This uses new port parameter properties: [`[transport] PB (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-PB), [`[transport] DG (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-DG), [`[transport] PG (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-PG), [`[transport] D2 (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-D2), and [`[transport] D3 (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-D3).
    - See [here](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#config-ports-used-by-rtps-udp) for the full overview of port usage.
  - All ports calculated using port parameter properties now warn if they overflow the 16 bit integer.
  - [`[rtps_discovery] SedpPortMode=probe`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-val-rtps_discovery-SedpPortMode-probe) and [`[transport] PortMode=probe (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-val-transport-rtps_udp-PortMode-probe) might make [config template customizations](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#run-time-configuration-adding-customizations) unnecessary.
- Added [`dds/OpenDDSConfigWrapper.h`](https://github.com/OpenDDS/OpenDDS/blob/DDS-3.29/dds/OpenDDSConfigWrapper.h) and [`dds/OpenDDSConfigWrapper.idl`](https://github.com/OpenDDS/OpenDDS/blob/DDS-3.29/dds/OpenDDSConfigWrapper.idl). ([PR #4659](https://github.com/OpenDDS/OpenDDS/pull/4659))
  - These files will provide defaults for various configuration macros.
  - These files should be included in preference to `dds/OpenDDSConfig.h`
- Added a new data member, `monotonic_timestamp` to the `InternalThreadBuiltInTopic` IDL struct. ([PR #4677](https://github.com/OpenDDS/OpenDDS/pull/4677))
  - `monotonic_timestamp` is the time of the sample was written (time of last update of this instance) on the monotonic clock.
  - On systems that don't support a monotonic clock, this will be the same value as the corresponding `SampleInfo`'s `source_timestamp`.
- The ParticipantLocation BIT instance is now published before participant discovery completes. ([PR #4693](https://github.com/OpenDDS/OpenDDS/pull/4693))
  - Applications can use ParticipantLocation to get notified that discovery is in progress. The spec-defined Participant BIT won't be published until participant discovery is complete.
- The Info Destination submessage is now used if present in incoming SPDP messages ([PR #4710](https://github.com/OpenDDS/OpenDDS/pull/4710))
- The ParticipantLocation BIT has a new data member: the SPDP user tag of the peer (0 if none present) ([PR #4711](https://github.com/OpenDDS/OpenDDS/pull/4711))
  - Also added the SPDP user tag to outbound messages which are directed to a specific destination
- [`[rtps_discovery] ResendPeriod`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-ResendPeriod) now accepts fractions of a second. ([PR #4712](https://github.com/OpenDDS/OpenDDS/pull/4712))
- OpenDDS now sends pre-emptive (pre-association) acknacks in a form that RTI Connext understands. ([PR #4735](https://github.com/OpenDDS/OpenDDS/pull/4735))
- Pre-association acknacks now fall off like heartbeats. ([PR #4735](https://github.com/OpenDDS/OpenDDS/pull/4735))

### Platform Support and Dependencies

- ACE/TAO
  - Added support for building with [ACE 8.0.0 / TAO 4.0.0](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-8_0_0).
  - Updated ACE 6/TAO 2 from 6.5.20 to [6.5.21](https://github.com/DOCGroup/ACE_TAO/releases/tag/ACE%2BTAO-6_5_21).
- CMake
  - Allow using the ACE/TAO master branch which now requires C++17. ([PR #4618](https://github.com/OpenDDS/OpenDDS/pull/4618))
- Building with CMake
  - Visual Studio now defaults to using at least C++11 with ACE 6/TAO 2 instead of C++03. ([PR #4618](https://github.com/OpenDDS/OpenDDS/pull/4618))
  - Fixed [configure error](https://github.com/OpenDDS/OpenDDS/issues/4645) when using [`OPENDDS_JUST_BUILD_HOST_TOOLS`](https://opendds.readthedocs.io/en/dds-3.29/devguide/building/index.html#cmake-var-OPENDDS_JUST_BUILD_HOST_TOOLS) with CMake <3.28. ([PR #4646](https://github.com/OpenDDS/OpenDDS/pull/4646))

### Removals

- Removed `OPENDDS_IGNORE_OPENDDSCONFIG_H_FILE` macro. ([PR #4687](https://github.com/OpenDDS/OpenDDS/pull/4687))
  - Users manually configuring a build will need to create `dds/OpenDDSConfig.h` which may be empty.

### Fixes

- When [`DCPSThreadStatusInterval`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-common-DCPSThreadStatusInterval) is enabled, threads that run the ACE Reactor now use timers instead of a time-limited `select()` system call to update the `InternalThreadBuiltInTopic`. ([PR #4677](https://github.com/OpenDDS/OpenDDS/pull/4677))
  - This allows the `InternalThreadBuiltInTopic` to be updated accurately on systems that suspend/resume and are configured for boottime timers.
- [`[rtps_discovery] MaxSpdpSequenceMsgResetChecks`](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-MaxSpdpSequenceMsgResetChecks) is recognized again. ([PR #4696](https://github.com/OpenDDS/OpenDDS/pull/4696))
- RtpsRelay: Recognize clients that are using different IP addresses for SPDP and SEDP. ([PR #4718](https://github.com/OpenDDS/OpenDDS/pull/4718))
- Fixed memory leak of remote locators in the RTPS/UDP transport. ([PR #4731](https://github.com/OpenDDS/OpenDDS/pull/4731))

### Documentation

- Documented [`RtpsRelay -LogHttp`](https://opendds.readthedocs.io/en/dds-3.29/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-LogHttp), [`RtpsRelay -AdmissionControlQueueSize`](https://opendds.readthedocs.io/en/dds-3.29/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AdmissionControlQueueSize), and [`RtpsRelay -AdmissionControlQueueDuration`](https://opendds.readthedocs.io/en/dds-3.29/devguide/internet_enabled_rtps.html#cmdoption-RtpsRelay-AdmissionControlQueueDuration). ([PR #4699](https://github.com/OpenDDS/OpenDDS/pull/4699))
- Documented [SPDP](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#spdp) and [SEDP](https://opendds.readthedocs.io/en/dds-3.29/devguide/run_time_configuration.html#sedp). ([PR #4699](https://github.com/OpenDDS/OpenDDS/pull/4699))

## Version 3.28.1 of OpenDDS

Released 2024-05-02

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.28.1).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.28.1).

### Additions

- Added [`OPENDDS_COMPILE_WARNINGS`](https://opendds.readthedocs.io/en/dds-3.28.1/devguide/building/index.html#cmake-var-OPENDDS_COMPILE_WARNINGS) and `configure` option `--compile-warnings=[WARNING|ERROR]` to enable additional compiler warnings and treating them as errors. ([PR #4558](https://github.com/OpenDDS/OpenDDS/pull/4558))
- Add a `configure` script option for MPC options requiring a value. ([PR #4574](https://github.com/OpenDDS/OpenDDS/pull/4574))
  - For example, `./configure --mpc:value_template build_flags+="-Wall -Werror"`.

### Platform Support and Dependencies

- Building with CMake
  - Fixed CMake saying it's missing the ACE library when using [`OPENDDS_ACE_TAO_SRC`](https://opendds.readthedocs.io/en/dds-3.28.1/devguide/building/index.html#cmake-var-OPENDDS_ACE_TAO_SRC) with an ACE/TAO outside of the build directory. ([PR #4604](https://github.com/OpenDDS/OpenDDS/pull/4604))

### Removals

- Values passed to the configure script via `--mpcopts` are no longer split on spaces. ([PR #4574](https://github.com/OpenDDS/OpenDDS/pull/4574))
  - For example, `./configure --mpcopts="-value_template build_flags+=-Wall -Werror"` must now be written as `./configure --mpcopts=-value_template --mpcopts="build_flags+=-Wall -Werror"`.

### Fixes

- Fixed incorrect usage of OpenSSL in `gov_gen` application. ([PR #4591](https://github.com/OpenDDS/OpenDDS/pull/4591))
- Fix bug where `Service_Participant::type_object_encoding` doesn't return configured value. ([PR #4593](https://github.com/OpenDDS/OpenDDS/pull/4593))
- Do not send heartbeats during a fragmented send in `rtps_udp`. ([PR #4603](https://github.com/OpenDDS/OpenDDS/pull/4603))

### Documentation

- Added [`[transport] send_buffer_size (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.28.1/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-send_buffer_size) and [`[transport] rcv_buffer_size (rtps_udp)`](https://opendds.readthedocs.io/en/dds-3.28.1/devguide/run_time_configuration.html#cfg-prop-transport-rtps_udp-rcv_buffer_size). ([PR #4602](https://github.com/OpenDDS/OpenDDS/pull/4602))

## Version 3.28.0 of OpenDDS

Released 2024-04-16

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.28).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.28).

### Additions

- Added an XCDR2 value writer that can be used to serialize static and dynamic samples to XCDR2 encoding format. ([PR #4421](https://github.com/OpenDDS/OpenDDS/pull/4421))
- Added utility to [flatten the index](https://opendds.readthedocs.io/en/dds-3.28/devguide/xtypes.html#xtypes-reading-collections-of-basic-types) to a multi-dimensional array represented by dynamic data. ([PR #4421](https://github.com/OpenDDS/OpenDDS/pull/4421))
- A new header, `dds/OpenDDSConfig.h` is generated by configure or CMake. ([PR #4482](https://github.com/OpenDDS/OpenDDS/pull/4482), [PR #4498](https://github.com/OpenDDS/OpenDDS/pull/4498))
  - Users manually configuring a build will need to create this file, which may be empty, or add `#define OPENDDS_IGNORE_OPENDDSCONFIG_H_FILE` to their `ace/config.h` file.
  - See [`dds/OpenDDSConfig.h.in`](https://github.com/OpenDDS/OpenDDS/blob/DDS-3.28/dds/OpenDDSConfig.h.in) for details.
- `ConfigStore`
  - Converted the transport and discovery loading and `domain` section to use `ConfigStore`. ([PR #4488](https://github.com/OpenDDS/OpenDDS/pull/4488), [PR #4475](https://github.com/OpenDDS/OpenDDS/pull/4475), [PR #4469](https://github.com/OpenDDS/OpenDDS/pull/4469), [PR #4454](https://github.com/OpenDDS/OpenDDS/pull/4454))
  - OpenDDS can now be configured with environment variables. ([PR #4491](https://github.com/OpenDDS/OpenDDS/pull/4491))
    - See [Configuration with Environment Variables](https://opendds.readthedocs.io/en/dds-3.28/devguide/run_time_configuration.html#config-environment-variables) for details.
  - OpenDDS now supports multiple config files. ([PR #4505](https://github.com/OpenDDS/OpenDDS/pull/4505))
    - See [Configuration Approach](https://opendds.readthedocs.io/en/dds-3.28/devguide/run_time_configuration.html#config-store-keys) for details.
  - The ConfigStore is available in Java. ([PR #4515](https://github.com/OpenDDS/OpenDDS/pull/4515))
- The `@value(x)` annotation is now supported on IDL enumerators when using the IDL-to-C++11 mapping. ([PR #4519](https://github.com/OpenDDS/OpenDDS/pull/4519))
  - See [@value(v)](https://opendds.readthedocs.io/en/dds-3.28/devguide/xtypes.html#xtypes-value) for details.
- The IDL for the Shapes example was updated for interoperability. ([PR #4528](https://github.com/OpenDDS/OpenDDS/pull/4528))
- Added [`[rtps_discovery] SpdpUserTag`](https://opendds.readthedocs.io/en/dds-3.28/devguide/run_time_configuration.html#cfg-prop-rtps_discovery-SpdpUserTag). ([PR #4533](https://github.com/OpenDDS/OpenDDS/pull/4533))
- The data type for the OpenDDS-specific Built-in ParticipantLocation Topic now includes the lease duration. ([PR #4545](https://github.com/OpenDDS/OpenDDS/pull/4545))
  - See [OpenDDSParticipantLocation Topic](https://opendds.readthedocs.io/en/dds-3.28/devguide/built_in_topics.html#built-in-topics-openddsparticipantlocation-topic) for details.
- Allow compile-time configuration of CLOCK_BOOTTIME as the clock used for timers ([PR #4568](https://github.com/OpenDDS/OpenDDS/pull/4568))
  - If the platform supports it, this can be done using `--boottime` when building with the configure script or [`OPENDDS_BOOTTIME_TIMERS`](https://opendds.readthedocs.io/en/dds-3.28/devguide/building/index.html#cmake-var-OPENDDS_BOOTTIME_TIMERS) when building with CMake.

### Platform Support and Dependencies

- Building with CMake
  - Fixed [building with CMake and Apple Clang on macOS](https://github.com/OpenDDS/OpenDDS/issues/4478) without setting `-DCMAKE_CXX_STANDARD=14` or using ACE 6. ([PR #4481](https://github.com/OpenDDS/OpenDDS/pull/4481), [PR #4487](https://github.com/OpenDDS/OpenDDS/pull/4487))
  - Added support for C++03 and some support for building ACE/TAO with the same compiler and C++ standard as OpenDDS. ([PR #4481](https://github.com/OpenDDS/OpenDDS/pull/4481), [PR #4487](https://github.com/OpenDDS/OpenDDS/pull/4487))
  - Fixed [building release builds on Windows at the same time as ACE/TAO](https://github.com/OpenDDS/OpenDDS/issues/4531) ([PR #4535](https://github.com/OpenDDS/OpenDDS/pull/4535))
  - Fixed [ACE/TAO build not getting Xerces path](https://github.com/OpenDDS/OpenDDS/issues/4375) when using [`OPENDDS_XERCES3`](https://opendds.readthedocs.io/en/dds-3.28/devguide/building/cmake.html#cmake-var-OPENDDS_XERCES3). ([PR #4572](https://github.com/OpenDDS/OpenDDS/pull/4572))

### Fixes

- The ValueReader and ValueWriter interfaces now use `ACE_CDR::Fixed` as the type of IDL fixed values ([PR #4466](https://github.com/OpenDDS/OpenDDS/pull/4466))
- CMake Config Package
  - Made [`opendds_target_sources(INCLUDE_BASE)`](https://opendds.readthedocs.io/en/dds-3.28/devguide/building/cmake.html#cmake-func-arg-opendds_target_sources-INCLUDE_BASE) work correctly in more cases, specifically involving generating an export header. ([PR #4489](https://github.com/OpenDDS/OpenDDS/pull/4489))
    - Added [`opendds_target_sources(EXPORT_HEADER_DIR)`](https://opendds.readthedocs.io/en/dds-3.28/devguide/building/cmake.html#cmake-func-arg-opendds_target_sources-EXPORT_HEADER_DIR) and [`opendds_export_header(DIR)`](https://opendds.readthedocs.io/en/dds-3.28/devguide/building/cmake.html#cmake-func-arg-opendds_export_header-DIR) as part of these changes.
- Fixed bug so ConfigStore entries generated by SEDP are cleaned up. ([PR #4540](https://github.com/OpenDDS/OpenDDS/pull/4540), [PR #4485](https://github.com/OpenDDS/OpenDDS/pull/4485))
- Fixed bug where various RtpsDiscoveryConfig setters didn't set. ([PR #4540](https://github.com/OpenDDS/OpenDDS/pull/4540), [PR #4485](https://github.com/OpenDDS/OpenDDS/pull/4485))
- Fixed bug where `vread` for unions used uninitialized memory. ([PR #4544](https://github.com/OpenDDS/OpenDDS/pull/4544))
- Fixed bug where an RTPS Reader gets stuck when heartbeat advances. ([PR #4548](https://github.com/OpenDDS/OpenDDS/pull/4548))
- XCDR2 KeyOnly serialization of union that has no key now has a delimiter for appendable and mutable extensibility. ([PR #4554](https://github.com/OpenDDS/OpenDDS/pull/4554))

### Documentation

- [Run-time Configuration](https://opendds.readthedocs.io/en/dds-3.28/devguide/run_time_configuration.html#config) ([PR #4564](https://github.com/OpenDDS/OpenDDS/pull/4564), [PR #4570](https://github.com/OpenDDS/OpenDDS/pull/4570), [PR #4467](https://github.com/OpenDDS/OpenDDS/pull/4467), [PR #4588](https://github.com/OpenDDS/OpenDDS/pull/4588))
  - Restructured configuration properties so they can be linked to directly.
    Also reviewed each property description to correct or add missing context as needed.
- [Introduction to OpenDDS](https://opendds.readthedocs.io/en/dds-3.28/devguide/introduction.html#introduction) ([PR #4467](https://github.com/OpenDDS/OpenDDS/pull/4467))
  - Added [Plugins](https://opendds.readthedocs.io/en/dds-3.28/devguide/introduction.html#plugins) to explain generally how discovery, transports, and security libraries must be initialized when statically linking these libraries.
  - Added summaries of important information needed to use the discovery and transport libraries.
- [Quality of Service](https://opendds.readthedocs.io/en/dds-3.28/devguide/quality_of_service.html#qos) ([PR #4520](https://github.com/OpenDDS/OpenDDS/pull/4520))
  - Added [Property QoS](https://opendds.readthedocs.io/en/dds-3.28/devguide/quality_of_service.html#qos-property), [Data Representation QoS](https://opendds.readthedocs.io/en/dds-3.28/devguide/quality_of_service.html#qos-data-representation), and [Type Consistency Enforcement QoS](https://opendds.readthedocs.io/en/dds-3.28/devguide/quality_of_service.html#qos-type-consistency-enforcement).
  - Every policy now has a box that says if it's mutable, if it affects writer-reader association, and a link to the spec definition.
    Also removed large default value tables and put the default values in these boxes.
  - Added links to the QoS policies.
- Added definitions for [instance](https://opendds.readthedocs.io/en/dds-3.28/glossary.html#term-Instance), [unregister](https://opendds.readthedocs.io/en/dds-3.28/glossary.html#term-Unregister), and [dispose](https://opendds.readthedocs.io/en/dds-3.28/glossary.html#term-Dispose) to the glossary. ([PR #4520](https://github.com/OpenDDS/OpenDDS/pull/4520))
- [DDS Security](https://opendds.readthedocs.io/en/dds-3.28/devguide/dds_security.html#sec)
  - Added summary of important information needed to use the security library. ([PR #4467](https://github.com/OpenDDS/OpenDDS/pull/4467))
  - Moved [Fnmatch Expressions](https://opendds.readthedocs.io/en/dds-3.28/devguide/annex.html#fnmatch-exprs) into an "annex" file so it can be common between security and partitions QoS. ([PR #4520](https://github.com/OpenDDS/OpenDDS/pull/4520))
- `ConfigStore`
  - Add [configuration capabilities](https://opendds.readthedocs.io/en/dds-3.28/devguide/run_time_configuration.html#run-time-configuration-configuration-approach) to DevGuide. ([PR #4556](https://github.com/OpenDDS/OpenDDS/pull/4556))

## Version 3.27.0 of OpenDDS

Released 2024-02-07

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.27).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.27).

### Additions

- Complete interfaces for dealing with DynamicData and DynamicTypes. ([PR #4320](https://github.com/OpenDDS/OpenDDS/pull/4320), [PR #4339](https://github.com/OpenDDS/OpenDDS/pull/4339))
- It is now possible to specify the [validity for individual publish/subscribe actions](https://opendds.readthedocs.io/en/dds-3.27/devguide/dds_security.html#dds-security-psr-validity) in DDS Security Permission documents.  This is an OpenDDS extension. ([PR #4344](https://github.com/OpenDDS/OpenDDS/pull/4344))
- Building with CMake
  - Added new options for [how to get ACE/TAO](https://opendds.readthedocs.io/en/dds-3.27/devguide/building/index.html#cmake-building-ace-tao). ([PR #4346](https://github.com/OpenDDS/OpenDDS/pull/4346))
- CMake Config Package
  - Added [`OPENDDS_ACE_VERSION`](https://opendds.readthedocs.io/en/dds-3.27/devguide/building/cmake.html#var-OPENDDS_ACE_VERSION) and [`OPENDDS_TAO_VERSION`](https://opendds.readthedocs.io/en/dds-3.27/devguide/building/cmake.html#var-OPENDDS_TAO_VERSION). ([PR #4346](https://github.com/OpenDDS/OpenDDS/pull/4346))
- Add a warning that `@optional` is not supported. ([PR #4355](https://github.com/OpenDDS/OpenDDS/pull/4355))
- Convert discovery configurations (`repository`, static discovery, `rtps_discovery` including templates) to key-value store. ([PR #4360](https://github.com/OpenDDS/OpenDDS/pull/4360), [PR #4361](https://github.com/OpenDDS/OpenDDS/pull/4361), [PR #4426](https://github.com/OpenDDS/OpenDDS/pull/4426), [PR #4411](https://github.com/OpenDDS/OpenDDS/pull/4411), [PR #4276](https://github.com/OpenDDS/OpenDDS/pull/4276), [PR #4347](https://github.com/OpenDDS/OpenDDS/pull/4347))
- Convert ICE configuration to key-value store. ([PR #4360](https://github.com/OpenDDS/OpenDDS/pull/4360), [PR #4361](https://github.com/OpenDDS/OpenDDS/pull/4361), [PR #4426](https://github.com/OpenDDS/OpenDDS/pull/4426), [PR #4411](https://github.com/OpenDDS/OpenDDS/pull/4411), [PR #4276](https://github.com/OpenDDS/OpenDDS/pull/4276), [PR #4347](https://github.com/OpenDDS/OpenDDS/pull/4347))
- Change `transport_template` and `rtps_discovery` template processing to not generate new keys. ([PR #4360](https://github.com/OpenDDS/OpenDDS/pull/4360), [PR #4361](https://github.com/OpenDDS/OpenDDS/pull/4361), [PR #4426](https://github.com/OpenDDS/OpenDDS/pull/4426), [PR #4411](https://github.com/OpenDDS/OpenDDS/pull/4411), [PR #4276](https://github.com/OpenDDS/OpenDDS/pull/4276), [PR #4347](https://github.com/OpenDDS/OpenDDS/pull/4347))

### Platform Support and Dependencies

- Improved support for configure script detection of clang on Linux ([PR #4449](https://github.com/OpenDDS/OpenDDS/pull/4449))
- When using Visual C++, OpenDDS can now be configured using `--std=c++NN` (NN = 17 or 20). ([PR #4452](https://github.com/OpenDDS/OpenDDS/pull/4452))

### Fixes

- Updated the [read](https://opendds.readthedocs.io/en/dds-3.27/devguide/xtypes.html#xtypes-interpreting-data-samples-with-dynamicdata) and [write](https://opendds.readthedocs.io/en/dds-3.27/devguide/xtypes.html#xtypes-populating-data-samples-with-dynamicdata) semantics of DynamicData for union, expandable collections (sequence and string), and optional member of an aggregated type. ([PR #4278](https://github.com/OpenDDS/OpenDDS/pull/4278))
- Fixed memory leak where instances were not cleaned up with exclusive ownership. ([PR #4343](https://github.com/OpenDDS/OpenDDS/pull/4343))
- Removed the special handling for sequence members with length code of 5,6, or 7. ([PR #4376](https://github.com/OpenDDS/OpenDDS/pull/4376))
- Reading data from a dynamic data object for a primitive type now must use `MEMBER_ID_INVALID` id. ([PR #4376](https://github.com/OpenDDS/OpenDDS/pull/4376))
- `create_datawriter` and `create_datareader` check if the topic belongs to the same participant as the publisher/subscriber. ([PR #4398](https://github.com/OpenDDS/OpenDDS/pull/4398))
- Fixed uninitialized `durability_service` in Topic QoS when using QoS-XML. ([PR #4424](https://github.com/OpenDDS/OpenDDS/pull/4424))
- Fixed a bug where compiling IDL with `-Lc++11 -Gequality` produced code outside of a namespace that didn't compile. ([PR #4450](https://github.com/OpenDDS/OpenDDS/pull/4450))
- `SedpLocalAddress` now defaults to `DCPSDefaultAddress` to behave like `SpdpLocalAddress` and `local_address`. ([PR #4451](https://github.com/OpenDDS/OpenDDS/pull/4451))

### Notes

- `TheParticipantFactory*` will now return a null pointer when `DCPSConfigFile` doesn't exist. ([PR #4372](https://github.com/OpenDDS/OpenDDS/pull/4372))

## Version 3.26.1 of OpenDDS

Released 2023-11-14

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.26.1).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.26.1).

### Fixes

* Building with CMake
    * Fixed [Issue #4328](https://github.com/OpenDDS/OpenDDS/issues/4328), where each run of CMake effectively always appended the MPC features to `default.features` in ACE. ([PR #4330](https://github.com/OpenDDS/OpenDDS/pull/4330))

* Fixed a corner case in RTPS ParameterList parsing ([PR #4336](https://github.com/OpenDDS/OpenDDS/pull/4336))
* Reject some types of invalid RTPS DataFrag submessages ([PR #4348](https://github.com/OpenDDS/OpenDDS/pull/4348))

## Version 3.26.0 of OpenDDS

Released 2023-10-23

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.26).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.26).

### Additions

* OpenDDS can now be built using CMake for most common scenarios. ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))
    * This is still considered somewhat experimental as it doesn't support [everything that an MPC-built OpenDDS currently can](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/index.html#cmake-known-limitations).
    * See [Building OpenDDS Using CMake](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/index.html#cmake-building) for details.

* Convert transport configurations (`rtps_udp`, `multicast`, `shmem`, `tcp`, `udp`) uses key-value store. ([PR #4162](https://github.com/OpenDDS/OpenDDS/pull/4162), [PR #4270](https://github.com/OpenDDS/OpenDDS/pull/4270), [PR #4272](https://github.com/OpenDDS/OpenDDS/pull/4272), [PR #4241](https://github.com/OpenDDS/OpenDDS/pull/4241), [PR #4242](https://github.com/OpenDDS/OpenDDS/pull/4242), [PR #4243](https://github.com/OpenDDS/OpenDDS/pull/4243), [PR #4249](https://github.com/OpenDDS/OpenDDS/pull/4249), [PR #4255](https://github.com/OpenDDS/OpenDDS/pull/4255))
* CMake Config Package
    * Added [`opendds_install_interface_files`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-opendds_install_interface_files) to help install IDL files and the files generated from them. ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))
    * Added [`OPENDDS_HOST_TOOLS`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#var-OPENDDS_HOST_TOOLS) and [`OPENDDS_ACE_TAO_HOST_TOOLS`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#var-OPENDDS_ACE_TAO_HOST_TOOLS) to allow cross compiling applications with both MPC and CMake-built OpenDDS. ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))
    * [`opendds_target_sources`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-opendds_target_sources):

        * Added [`opendds_target_sources(INCLUDE_BASE)`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-arg-opendds_target_sources-INCLUDE_BASE) to preserve the directory structure of the IDL files for compiling the resulting generated files and installing everything using [`opendds_install_interface_files`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-opendds_install_interface_files). ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))
        * Added [`opendds_target_sources(USE_VERSIONED_NAMESPACE)`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-arg-opendds_target_sources-USE_VERSIONED_NAMESPACE) as a shortcut to the `-Wb,versioning_\*` IDL compiler options. ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))

* Support sending DynamicDataAdapter sample via DynamicDataWriter ([PR #4226](https://github.com/OpenDDS/OpenDDS/pull/4226))
* Added export macro to ConditionImpl ([PR #4295](https://github.com/OpenDDS/OpenDDS/pull/4295))

### Deprecations

* Deprecated [`OPENDDS_FILENAME_ONLY_INCLUDES`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#var-OPENDDS_FILENAME_ONLY_INCLUDES) in favor of [`opendds_target_sources(INCLUDE_BASE)`](https://opendds.readthedocs.io/en/dds-3.26/devguide/building/cmake.html#func-arg-opendds_target_sources-INCLUDE_BASE). ([PR #4203](https://github.com/OpenDDS/OpenDDS/pull/4203), [PR #4314](https://github.com/OpenDDS/OpenDDS/pull/4314))

### Fixes

* Improved the [subject name](https://opendds.readthedocs.io/en/dds-3.26/devguide/dds_security.html#dds-security-subject-name) parsing to better conform to the DDS Security spec. ([PR #4201](https://github.com/OpenDDS/OpenDDS/pull/4201))
    * The order of attributes in subject names is now significant when comparing them.

* Remove from TypeLookupService when remote endpoint is removed from SEDP ([PR #4216](https://github.com/OpenDDS/OpenDDS/pull/4216))
* WaitSet is now notified when DataWriter liveliness is lost. ([PR #4223](https://github.com/OpenDDS/OpenDDS/pull/4223))
* ICE doesn't use IPv4-mapped IPv6 addresses anymore. ([PR #4230](https://github.com/OpenDDS/OpenDDS/pull/4230))
* Efficiency: Remove per-element locking in JobQueue ([PR #4253](https://github.com/OpenDDS/OpenDDS/pull/4253))
* RtpsRelay: fixed bug in record_activity's use of remove in GuidAddrSet ([PR #4254](https://github.com/OpenDDS/OpenDDS/pull/4254))
* Fix warnings in typeobject_generator when using TAO 3 ([PR #4262](https://github.com/OpenDDS/OpenDDS/pull/4262))
* Fix null pointer when participant is absent when updating locators ([PR #4265](https://github.com/OpenDDS/OpenDDS/pull/4265))
* Initialize variables in TypeObject to silence warnings ([PR #4292](https://github.com/OpenDDS/OpenDDS/pull/4292))
* RtpsRelay: Use ACE_Message_Block's locking strategy for cached SPDP to fix tsan warning ([PR #4293](https://github.com/OpenDDS/OpenDDS/pull/4293))
* Fix tsan warning in ReactorTask ([PR #4298](https://github.com/OpenDDS/OpenDDS/pull/4298))

### Documentation

* Removed documentation for `-Grapidjson` option of `opendds_idl` that was removed in 3.20.0 ([PR #4231](https://github.com/OpenDDS/OpenDDS/pull/4231))
* Remove reference to mailing lists ([PR #4234](https://github.com/OpenDDS/OpenDDS/pull/4234))
* Restructured parts of [DDS Security](https://opendds.readthedocs.io/en/dds-3.26/devguide/dds_security.html#dds-security) page and expanded documentation of some XML security document elements. ([PR #4281](https://github.com/OpenDDS/OpenDDS/pull/4281))
* OS-specific instructions will now be automatically selected based on the browser's user agent. ([PR #4281](https://github.com/OpenDDS/OpenDDS/pull/4281))
* OMG specification section references are now links to that section in the specification PDF. ([PR #4281](https://github.com/OpenDDS/OpenDDS/pull/4281))
* Move build and install instructions to DevGuide ([PR #4294](https://github.com/OpenDDS/OpenDDS/pull/4294))
* Incorporate the quick start guides, FAQ, and shapes demo into the DevGuide. ([PR #4297](https://github.com/OpenDDS/OpenDDS/pull/4297))

### Notes

* Using Perl 5.38.0 might prevent TAO from building properly, see [here](https://github.com/DOCGroup/ACE_TAO/issues/2148) for details.

## Version 3.25.0 of OpenDDS

Released 2023-07-20

Download [this release on GitHub](https://github.com/OpenDDS/OpenDDS/releases/tag/DDS-3.25).

Read [the documentation for this release on Read the Docs](https://opendds.readthedocs.io/en/dds-3.25).

### Additions

* The Observer interface now has support for dispose and unregister. ([PR #4137](https://github.com/OpenDDS/OpenDDS/pull/4137))
* OpenDDS now stores configuration information in a key-value store. ([PR #4138](https://github.com/OpenDDS/OpenDDS/pull/4138), [PR #4134](https://github.com/OpenDDS/OpenDDS/pull/4134), [PR #4151](https://github.com/OpenDDS/OpenDDS/pull/4151))
    * Configuration values can be set via API, config file, or command line.

        * Currently applies to the common section and common transport configuration.

* Added `encode_to_string`, `encode_to_bytes`, `decode_from_string`, and `decode_from_bytes` to `TypeSupport`. ([PR #4144](https://github.com/OpenDDS/OpenDDS/pull/4144), [PR #4122](https://github.com/OpenDDS/OpenDDS/pull/4122), [PR #4133](https://github.com/OpenDDS/OpenDDS/pull/4133), [PR #4135](https://github.com/OpenDDS/OpenDDS/pull/4135))
    * These methods convert samples to and from other formats.
    * Currently only `OpenDDS::DCPS::JSON_DATA_REPRESENTATION` is supported.

* Add `-Gequality` option to opendds_idl to generate `==` and `!=` for structs and unions. ([PR #4154](https://github.com/OpenDDS/OpenDDS/pull/4154))
    * The members of the struct or union must have a type that could appear in a DDS topic and be supported by opendds_idl.
    * The motivation for this change was to make the generated code more useful as many users go on to define these operators.

* CMake Config Package

    * Added [executable targets](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#cmake-executables). ([PR #4160](https://github.com/OpenDDS/OpenDDS/pull/4160))
    * [`OPENDDS_CMAKE_VERBOSE`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#var-OPENDDS_CMAKE_VERBOSE) output has been expanded, but now accepts a list of categories to control how much is logged. ([PR #4160](https://github.com/OpenDDS/OpenDDS/pull/4160))
    * Added [`opendds_export_header`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-opendds_export_header) to generate an export header. ([PR #4160](https://github.com/OpenDDS/OpenDDS/pull/4160))
    * [`opendds_target_sources`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-opendds_target_sources):
        * Added [`opendds_target_sources(GENERATE_SERVER_SKELETONS)`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-arg-opendds_target_sources-GENERATE_SERVER_SKELETONS) to allow `tao_idl` to generate code for CORBA servers. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))
        * Added [`opendds_target_sources(AUTO_LINK)`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-arg-opendds_target_sources-AUTO_LINK) as a fine-grained version of [`OPENDDS_AUTO_LINK_DCPS`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#var-OPENDDS_AUTO_LINK_DCPS). ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))
        * Added [`opendds_target_sources(SKIP_TAO_IDL)`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-arg-opendds_target_sources-SKIP_TAO_IDL) to disable `tao_idl`. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))
        * Added [`opendds_target_sources(SKIP_OPENDDS_IDL)`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-arg-opendds_target_sources-SKIP_OPENDDS_IDL) to disable `opendds_idl`. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))
        * Added [`opendds_target_sources(USE_EXPORT)`](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#func-arg-opendds_target_sources-USE_EXPORT) to allow overriding the generated export header with an existing one. ([PR #4160](https://github.com/OpenDDS/OpenDDS/pull/4160))

    * Libraries and features can be passed to `find_package(OpenDDS COMPONENTS)` to change what is required. ([PR #4160](https://github.com/OpenDDS/OpenDDS/pull/4160), [PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))

        * See [Components](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html#cmake-components) for details.

### Security

* Fixed null pointer exception caused by RTPS Parameters with incorrect zero size. ([PR #4197](https://github.com/OpenDDS/OpenDDS/pull/4197))

### Fixes

* CMake Config Package
    * Made linking dependencies and macro definitions closer match using MPC with OpenDDS and TAO. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))
    * Fixed issues with passing `OPENDDS_IDL_OPTIONS -SI` to `opendds_target_sources`. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))

* Fixed issue deserializing bounded sequences with JSON ([PR #4150](https://github.com/OpenDDS/OpenDDS/pull/4150))
    * The deserialization will fail if the JSON input contains more elements than the bounded sequence can hold.

* Updated the RtpsRelay's tracking of client IP addresses so they are removed when no longer used. ([PR #4202](https://github.com/OpenDDS/OpenDDS/pull/4202))

    * The RtpsRelay configuration option -MaxAddrSetSize was renamed to -MaxIpsPerClient

### Documentation

* Moved various markdown files into the Sphinx documentation so that they are now included along with the Developer's Guide: ([PR #4139](https://github.com/OpenDDS/OpenDDS/pull/4139))
    * `INSTALL.md` is now [Building and Installing](https://opendds.readthedocs.io/en/dds-3.25/building/index.html).
    * `docs/dependencies.md` is now [Dependencies](https://opendds.readthedocs.io/en/dds-3.25/building/dependencies.html).
    * `docs/cmake.md` is now [Using OpenDDS in a CMake Project](https://opendds.readthedocs.io/en/dds-3.25/building/cmake.html).
    * `docs/android.md` is now [Android](https://opendds.readthedocs.io/en/dds-3.25/building/android.html).
    * `docs/ios.md` is now [iOS](https://opendds.readthedocs.io/en/dds-3.25/building/ios.html).

* Restructured how the documentation is presented to cleanly separate the Developer's Guide and internal documentation. ([PR #4139](https://github.com/OpenDDS/OpenDDS/pull/4139))
* Added a [proper main page](https://opendds.readthedocs.io/en/dds-3.25/index.html). ([PR #4139](https://github.com/OpenDDS/OpenDDS/pull/4139))
* Added [Glossary](https://opendds.readthedocs.io/en/dds-3.25/glossary.html). ([PR #4139](https://github.com/OpenDDS/OpenDDS/pull/4139))
* In addition to [`NEWS.md`](https://github.com/OpenDDS/OpenDDS/blob/DDS-3.25/NEWS.md), started adding release notes to [Release Notes](https://opendds.readthedocs.io/en/dds-3.25/news.html). ([PR #4125](https://github.com/OpenDDS/OpenDDS/pull/4125))

### Notes

* CMake Config Package

    * `OPENDDS_TARGET_SOURCES` is now called `opendds_target_sources`. ([PR #4140](https://github.com/OpenDDS/OpenDDS/pull/4140))

        * CMake macros and functions names are case insensitive, so this should have no effect on CMake code.

## Version 3.24.2 of OpenDDS
OpenDDS 3.24.2 was released on Jun 30 2023.

### Security:
- Fixed a vulnerability in the rtps_udp transport where an acknowledgement sequence number beyond the maximum expected by the writer leads to an assert and incorrect state. (#4155)
  - Thanks to Seulbae Kim (@squizz617) for discovering this.

### Fixes:
- Fixed leaked shared memory by the shared memory transport. (#4171)
  - For a 100% fix, a new ACE version including https://github.com/DOCGroup/ACE_TAO/pull/2077 must be used.
- Fixed bug introduced by #4120 (#4180, #4184)
  - The fix introduced in #4120 causes the TransportClient to silently drop messages when the client's guid is not initialized.
    This causes issues for TransportClients that send messages to the transport before association.
    One such example is a DataWriter with liveliness configured.
    The DataWriter will send liveliness messages to the transport (which will be dropped) and hang waiting for them to be delivered.
  - The solution was set the guid for a TransportClient before calling any method that uses the guid.

### Notes:
- #4180 required changes in InfoRepoDiscovery's IDL, so InfoRepo compatibility with older versions has been broken.

## Version 3.24.1 of OpenDDS
OpenDDS 3.24.1 was released on Apr 21 2023.

### Fixes:
- Fixed compile warnings in TypeSupport that can happen with GCC and `-O2` or higher (#4117)
- Fixed compile error in TypeSupport for IDL that contains a typedef of a typedef (#4117)
- Fixed bug in the tcp transport where readers and writers can fail to associate (#4120)
- Fixed issue in some headers that could leak `#pragma pack (push, 8)` into user code on Visual Studio (#4123)
- Fixed theoretical infinite loop in rtps_udp transport code (#4124)

### Documentation:
- Removed invalid links and references in README and the Developer's Guide and fixed other minor issues (#4115, #4116, #4121, #4126)
- Changed theme used by the Sphinx documentation to make the Developer's Guide easier to navigate (#4127)
- Added copy buttons to embedded code and code-like examples (#4127)

## Version 3.24.0 of OpenDDS
OpenDDS 3.24.0 was released on Apr 11 2023.

### Additions:
- The OpenDDS Developer's Guide is now available at https://opendds.readthedocs.io/ (#4051, #4094, #4092, #4100, #4101, #4095, #4103, #4102, #4104, #4105)
  - The Sphinx/reStructuredText source for this new format is now located in the repo at `docs/devguide`
- DOCGroup ACE6/TAO2 is now the default ACE/TAO for OpenDDS, OCI ACE/TAO is no longer supported (#4069)
- Dynamic content subscription (#3988)
  - This allows `DynamicDataReader`s to use `QueryCondition` and `ContentFilteredTopic` and allows `DynamicDataWriter`s to do filtering on behalf of matched `DataReader`s that use `ContentFilteredTopic`.
- `DynamicData`:
  - Can now read and write enum members as strings (#4022)
  - `get_int64_value` and `get_uint64_value` can now cast from different types (#4078)
  - `DynamicDataImpl` now uses lazy initialization to reduce memory usage (#4024)
- Added aliases for IDL types from XTypes spec such as `DDS::UInt32` (#3994)
  - See `DdsDcpsCore.idl` for all of them.
- Added PublicationMatchedStatus Current Count To RtpsRelay Statistics (#4006)
- Allow reassembly of overlapping fragment ranges in RTPS (#4035, #4047)
- Can now cross-compile on macOS (#4048)
- Added hardening features to RtpsRelay (#4045)
  - These are configured with the new options `-MaxAddrSetSize` and `-RejectedAddressDuration`.
- Added `OPENDDS_AUTO_LINK_DCPS` and `OPENDDS_USE_CORRECT_INCLUDE_SCOPE` global options to the CMake package (#4071)
- Expanded support for using C++ keywords in IDL (#4073)
- Improved support for anonymous types in unions branches (#4078)
- IDL file and generated TypeSupport.idl can now be in different directories (#4077)

### Fixes:
- Fixed `rtps_relay_address_change` deadlocks (#3989)
- Fixed RtpsUdpTransport data race from `relay_stun_mutex_` (#3990)
- Fixed invalid socket handles in RtpsUdpTransport (#4002)
- Fixed index increment in `GuidPartitionTable::prepare_relay_partitions` (#4005)
- Fixed a bug in content filtering with enum comparisons on serialized samples (#4038)
- Fixed transport config and transport instance derived from template conflicting (#4058)
- Improved reliability of the shared memory transport (#4028)
- Secure writers and readers in same participant can now associate (#4041)
- Fixed issue with using `-o` in `tao_idl`/`opendds_idl` options in `OPENDDS_TARGET_SOURCES` and those directories are now automatically included (#4071)
- XTypes (#4078):
  - `TypeObject`s struct and union members used to be sorted by member ID, but they are now sorted by declaration order as the XTypes spec calls for.
    By default member IDs increment starting at 0, and in that case the `TypeObject`s will be the same.
    If `@autoid(hash)`, `--default-autoid hash`, or `@id(ID)` are being used then the order could be different.
    This could cause some reader/writer matching incompatibility with older versions of OpenDDS:
    - Topics with final and appendable structs will no longer match.
    - If `DISALLOW_TYPE_COERCION` QoS is being used, then all topics where the order differ will not longer match.
      Note that this is true for any time the type hash changes.
    - Pass the `--old-typeobject-member-order` option to `opendds_idl` to use the non-standard order.
  - The size of XCDR2 member parameters in mutable structs and unions is now correctly interpreted when the "length code" is 5, 6, or 7.
    - This is an optimization that OpenDDS doesn't serialize samples with, so this could only be an issue when dealing with samples from other DDS implementations.
  - `DynamicDataImpl` (`DynamicData` made by `DynamicDataFactory` that can be passed to `DynamicDataWriter`):
    - `get_member_id_at_index` now returns ids for members that haven't been initialized yet.
    - Fixed incorrect serialization of keyed unions for instance registration, disposal, and unregistration samples.
    - Fixed errors from serializing some cases of arrays and sequences.

### Notes:
- Release files will only be uploaded to GitHub from now on
- `OpenDDS::DCPS::RepoId` has been removed, if needed use `OpenDDS::DCPS::GUID_t` instead (#3972)

## Version 3.23.1 of OpenDDS
OpenDDS 3.23.1 was released on Feb 1 2023.

### Fixes:

- Addressed a DDS Security issue where participants can sign their own permissions file if the same CA is used for both identity and permissions (#3992)
- Addressed CVE-2023-23932, where untrusted sources can use invalid CDR strings in RTPS messages to crash OpenDDS applications (#4010, #4016, #4018)
  - Thanks to Seulbae Kim (@squizz617) for discovering this.
- Fixed an issue in `DynamicData::get_*_values` and `print_dynamic_data` (#3952)
- Fixed a bug where `DynamicDataReader` wouldn't be able to read a topic type with final or mutable extensibility (#3993)
- Fixed race conditions involving reference counted objects (#3999)

## Version 3.23.0 of OpenDDS
OpenDDS 3.23.0 was released on Dec 21 2022.

### Additions:
- DataRepresentationQosPolicy and TypeConsistencyEnforcementQosPolicy can be set through XML (#3763)
- RTPS send queue performance improvements (#3794)
- Cross-compiling improvements (#3853)
- New support for DynamicDataWriter and enhanced support for DynamicDataReader (#3827, #3727, #3871, #3718, #3830, #3893, #3904, #3885, #3933, #3935)
- New config option for RtpsDiscovery `SpdpRequestRandomPort` (#3903)
- New `opendds_mwc.pl` Wrapper Script (#3821, #3913)
- Improve support for loading signed documents (#3864)

### Fixes:
- Unauthenticated participant leads to invalid iterator (#3748)
- Shmem Association race (#3549)
- Shmem and tcp null pointer (#3779)
- Submodule checkout on Windows (#3812)

### Notes:
- Docker images are built for release tags https://github.com/objectcomputing/OpenDDS/pkgs/container/opendds (#3776)

## Version 3.22.0 of OpenDDS
OpenDDS 3.22.0 was released on Sep 16 2022.

### Additions:
- Sequences in FACE mapping: support == for any type (#3604)
- Implement instance security methods from DDS Security Spec (#3557)
- Added meta-discovery server to RtpsRelay (#3655)
- Support building for VxWorks 21.03 (#3723, #3740)
- Alive and active flags now have timestamps in RtpsRelay (#3579)
- Static initializers for registration of TypeSupport objects (#3736)

### Fixes:
- Fixed bug where partitions for RtpsRelay client were not updated (#3583)
- Fixed data race on status flag which causes missing listener invocation for BIT readers (#3584)
- Fixed bug where SEDP removes crypto handles before dissassociating (#3597)
- Fixed null BIT subscriber in ConnectionRecord (#3610)
- Fixed bug where user data reverts to original for RtpsRelay clients (#3613)
- Removed warning about unexpected register in MulticastManager (#3608)
- Fixed reference counting issue that blocks SPDP shutdown (#3619)
- Fixed dds_suppress_anys=0 (#3656)
- Ignore interfaces with no FQDN in AddressLookup (#3660)
- Fixed memory leak where DataWriter doesn't remove unregistered instances (#3684)
- Update TransportClient's use of PendingAssoc's lock (#3652)
- Clone Google Test and RapidJSON if not found (#3691)
- Set extensibility on enums (#3686)
- Do not use fixed-size buffer for partition parsing (#3704)
- Prevent Use Of IPv4-mapped IPv6 'Any' Addresses In RTPS Locators (#3713)
- Fix SEGV in shutdown when using monitor (#3732)
- Crash from missing BIT reader in shutdown (#3741)

### Notes:
- Removed wait param in TransportRegistry::create_inst (#3644)
- Changed Multicast Group Join Errors to Warnings (#3558)
- Remove Leading `::` from `TypeObject` Names (#3679)
- Updates to the ValueReader/ValueWriter/ValueDispatcher framework (#3719)
- Updates to Dockerfile (#3737)

## Version 3.21.0 of OpenDDS
OpenDDS 3.21.0 was released on Jun 24 2022.

### Additions:
- Reduced code generation for XTypes (#3456)
- `ValueWriter::begin_struct_member` now takes a member descriptor for identifying key fields (#3459)
- Added detailed logging for invalid QoS (#3475)
- Added example usage for `inspect` (#3493)
- RTPS:
  - Added debug logging for non-final RTPS messages (#3504)
  - `ConnectionRecord` now reports the round-trip latency to the RtpsRelay (#3506)

### Fixes:
- Add locking to `RecorderImpl` (#3531)
- Fixed minor issues with choosing addresses and hostnames in `NetworkResource` (#3527)
- RTPS:
  - `PropertySeq` now checks for invalid length (#3432)
  - `UseXTypes` RTPS discovery option now accepts descriptive values (#3493)
    - This was added in OpenDDS 3.20.0, but wasn't functional.
  - Performance improvements for RTPS (#3500, #3508)
  - Fixed a bug where heartbeats were being sent to readers that didn't exist anymore (#3540)

## Version 3.20.0 of OpenDDS
OpenDDS 3.20.0 was released on Mar 25 2022.

### Additions:
- Added the `host_name` shared memory transport config option (#3386)
- Added an example test for demonstrating issues (#3322)
- Added the `--old-typeobject-encoding` option to `opendds_idl` for compatibility with `TypeObject` before OpenDDS 3.18.0 (#3263)
- Added return code to `ServiceParticipant::shutdown()` (#3159, #3270)
- CMake Module:
  - Improved support for installing CMake projects that use OpenDDS (#3315, #3354, #3367, #3368, #3393)
    - OpenDDS, ACE, and TAO libraries can now be installed using `install(IMPORTED_RUNTIME_ARTIFACTS)` if using CMake 3.21 or later
      - To help facilitate this, a new function called `opendds_get_library_dependencies` has been added.
    - To help install generated files, `OPENDDS_TARGET_SOURCES` now adds lists of the files that where passed in and generated that are part of the `PUBLIC` and `INTERFACE` scopes as properties on the target
    - See `docs/cmake.md` for details on all of these new features
  - Added an `OPENDDS_DEFAULT_SCOPE` option that allows changing the default scope of `OPENDDS_TARGET_SOURCES` (#3315)
  - Support `INSTALL_LIB` being used with `make install` to change the name of the `lib` directory (#2879)
    - NOTE: This required changing the CMake module installation destination from `lib` to `share`.

### Platform Support and Dependencies:
- Support for Visual Studio 2022 (#3267)
- Updated to work with the C++20 standard library (#3288)
- Support for OpenSSL 3.0.1 and later (#3358, #3404)
- Updated Wireshark dissector to work with GLib 2.68 and later (#2918)
- Removed Boost as an optional dependency (#3323)
- Updated the RapidJSON submodule (#3284)

### Fixes:
- Fixed issue preventing 2 `sequence<string>` anonymous types in the same struct (#3415)
- Fixed issues with entity association when using the multicast transport (#3377)
- Fixed issue #3268, a segfault in `opendds_idl` (#3374)
- Fixed thread safety of `DataReaderImpl_T`'s allocator (#3335, #3403)
- Improvements to how data representation is handled (#3233)
- Fixed instance lifetime issue with `assert_liveliness` (#3241)
- RTPS:
  - Improved internal handling of remote addresses to reduce initial traffic (#3375)
  - General ICE improvements (#3298, #3218)
  - Improvements to RtpsRelay (#3257, #3240, #3237)
  - Check for invalid RTPS Parameter length (#3405)
- CMake Module:
  - Fixed issue when using `install(EXPORT)` on a target used with `OPENDDS_TARGET_SOURCES` (#3315)
  - Fixed issue #1297 where `opendds_idl` generates an incorrect include path (#3315)

## Version 3.19.0 of OpenDDS
OpenDDS 3.19.0 was released on Dec 10 2021.

### Additions:
- XTypes: Dynamic Language Binding (#2976)
  - Read support only in this version
  - New `inspect` tool that prints data samples read from a topic in text form
  - See section 16.7 of the Developer's Guide for details
- CDR Encapsulation support for non-rtps_udp transports (#3135)
  - When XCDR2 is enabled in DataRepresentationQosPolicy, these transports can use mutable and extensible extensibility
- Enhanced RtpsRelay support (#3208, #3116, #3094)
- RTPS transport-level statistics (#3166)
- Made the allocators in TransportReceiveStrategy configurable (#3170)
- Option to simulate lossy network (#3138)
- Configurable maximum participants in discovery (#3145)
- Extend ValueWriter/ValueReader with array based operations (#3140)
- Extend RawDataSample with the header to support XCDR2 streams (#3028)
- DCPSLogLevel config option, see section 7.6 of the Developer's Guide for details (#3113, #3158)

### Fixes:
- Source IP check override configuration (#3195)
- Update use of receive address in RtpsUdpDataLink::accumulate_addresses (#3191)
- Updated Node.js/V8 support (#3188, #3177)
- Better support for DDS Security static library builds (#3122)
- TransportReceiveStrategy: fixed issue with response queue (#3136)
- Remove broken fragment resend early return check (#3095)
- Added special-case handling for PID_PROPERTY_LIST interop (#3057)
- SEDP sequencing (#3068, #3116)
- MultiTopic robustness (#2988)
- Fixed issue with `find_package(Threads)` on recent CMake releases when calling `find_package(OpenDDS)` before a C/C++ project has been declared (#3093)

### Notes:
- configure: Add vs2022 as a compiler option (#3169)
- MSVC++ 12.0 updates (#3075)
- Fixed dependency cycle when `OPENDDS_TARGET_SOURCES` is used on a CMake target that also has Qt MOC source files (#3093)

## Version 3.18.1 of OpenDDS
OpenDDS 3.18.1 was released on Sep 24 2021.

### Fixes:
- Improve RTPS messaging behaviors under IPv6 (#2923)
- Fixed a few rtps_udp transport issues (#2954, #2997, #2998, #3009, #3013, #3027)
- Configurable parameters for RTPS Discovery lease durations (#2999)
- Auth resend backs off (more delay over time) (#2937, #2984)
- Input validity check for RTPS Parameters (#2917), sequences (#2944), addresses (#2981, #3016), locators (#3000)
- Fragment reassembly fixes (#2960)
- Type lookup service fixes (#2941)
- Fixed generation of unreachable code in operator<< (#2962)
- RtpsRelay logging and related changes (#2936, #2980, #2979, #2978, 2987, #2996, #2832)
- XML QoS loader can now use custom error handlers (#2961)
- CMake: Prevent Duplicate BUILD_DLL creation (#2977)
- CMake: Assign runtime library tao_idl on MSVC (#2990)

## Version 3.18.0 of OpenDDS
OpenDDS 3.18.0 was released on Aug 24 2021.

### Additions:
- IDL4 explicitly-named integer types (#2814, #2857, #2862)
  - The existing IDL integer types, `short`, `long`, and `long long`, now have new aliases, which are `int16`, `int32`, and `int64` respectively, along with unsigned versions of them like `uint32`.
  - There are also two new distinct integer types: `int8` and `uint8`.
- RTPS:
  - Added the `LeaseExtension` RTPS discovery config option that extends the lease of discovered participants (#2869)
  - Added the `SedpPassiveConnectDuration` RTPS discovery config option (#2847)
  - Improved reassembly of fragments by adding an expiration to them (#2848)
    - Added the `SedpFragmentReassemblyTimeout` RTPS discovery config option to control this.
  - Use preallocated buffers in `RtpsUdpDataLink` (#2901)
    - Added the `anticipated_fragments` RTPS transport config option to scale how much memory is preallocated for packet customization and fragments buffers.
  - To try to reduce possible network congestion, temporarily increase the heartbeat send period while they go unanswered (#2911, #2913, #2915)
  - Added the `SendBufferSize` and `RecvBufferSize` RTPS discovery config options to set the buffer sizes for the sockets used for discovery (#2935)
- The QoS XML Handler can now take input from a string (#2439)

### Fixes:
- RTPS:
  - Fixed `RtpsUdpDataLink` leaking remote writers on failed associations (#2812)
  - Fixed `TypeObject` encoding compatibly and consistency issues (#2749, #2804)
  - Fixed local/local RTPS associations not properly notifying liveliness (#2783)
  - Fixed durable data not being delivered in the right order (#2728)
  - `RtpsUdpDataLink` will no longer purge durable data (#2690)
  - Fixed writers of fragmented data samples having issues reconnecting with readers (#2930)
  - Fixed non-durable readers receiving historical samples (#2914)
  - Fixed issues with security permissions and governance XML file parsing (#2896, #2912, #2916)
    - `<id_range>`s in domain id sets can now omit `<max>` in permissions and governance files.
      - This means `<id_range><min>0</min></id_range>` will now mean all domains.
    - Fix date/time in `<not_before>` and `<not_after>` in permissions grants always being interpreted as local time and fix issues with parsing time zone offsets.
    - Fixed settings for multiple `<domain_rule>`s in governance files ending up just being copies of the first domain rule.
    - Allow using `1`/`0` in addition to `TRUE`/`FALSE` and `true`/`false` for boolean values.
  - RtpsRelay fixes and improvements (#2899, #2895, #2887, #2884, #2864, #2881, #2776, #2761, #2751, #2717, #2710, #2927, #2929, #2928, #2921)
- Fixed `Topic`s returned from `find_topic` not being distinct entities (#2731)
- Try to workaround faulty DNS when getting the FQDN (#2677)
- Fixed `configure --wireshark-cmake` not working on Linux (#2679)
- Fixed an invalid memory write in `SporadicTask` (#2685)
- Fixed occasional deadlocks in `DataReaderImpl` and `SubscriberImpl` associated with presentation QoS (#2886, #2903)
- `make install`:
  - Use `$(INSTALL_LIB)` instead of hardcoded `lib` for Java-related files (#2740)
  - Use relative links in `$(INSTALL_PREFIX)/share` (#2780)
  - Fix headers unnecessarily getting installed to `$(INSTALL_PREFIX)/include/DCPS` (#2864)

### Notes:
- Fixed a spelling error for the `DCPSChunkAssociationMultiplier` config option (#2723)
  - The old spelling, `DCPSChunkAssociationMutltiplier` (with an extra "t" in "Multiplier"), will continue to also be accepted for the time being.

## Version 3.17.0 of OpenDDS
OpenDDS 3.17.0 was released on May 18 2021.

### Additions:
- Support for converting samples to and from JSON (#2312)
  - This requires RapidJSON, so it is now installed along with OpenDDS if it was configured (#2426)
    - NOTE: This might conflict with an existing RapidJSON installation.
- Support for `ignore_member_names` in the XTypes type consistency enforcement QoS (#2364)
- Internal tracking of and reuse of instance handles (#2530, #2557)
- `--install-origin-relative` configure script option for installing with RPATH relative to `$ORIGIN` (#2651)
- RTPS:
  - RTPS message logging (#2458)
  - RTPS performance logging (#2477)
  - Add logging to measure latency of RTPS discovery and association (#2511)
  - Consolidate RTPS messages based on time (#2534)
  - `RtpsUdpDataLink` can now handle more than one unicast address (#2653)

### Fixes:
- DiscoveryBase: additional iterator checks (#2421)
- Improve memory usage (#2481)
- Allow Java with `linux-cross` in configure script, Fixes #2518 (#2519)
- Fix listeners not being invoked when remote participant times out (#2602, #2650)
- RTPS:
  - `RtpsRelay` improvements (#2402, #2442, #2484, #2578, #2598)
  - `RtpsUdpDataLink::flush_send_queue_task_` cleanup (#2544)
- Security:
  - Auth plugin: check for one of the expected handshake message types (#2551)
  - Fixed re-keying the endpoints that use derived keys (#2623)
- Type Support Generation:
  - Use a leading `::` to qualify generated C++ scoped names (#2350)
  - `opendds_idl` fix for underscore fields (#2377)
  - Make initialization of static XTypes type support data tread-safe in C++03 (#2362, #2389)
  - Clean up JNI local references, fixes runtime issues with large types (#2465, #2497)
  - Corrected serialization for XCDR2 mutable unions. (#2471)
  - Fix for include of a TAO pidl sequence using the `TAO_ROOT`-based path (#2566)
  - Generate Typecode identifiers needed by `tao_idl` when using C++11 Mapping (#2582, #2627)
  - Support IDL modules and topic types that are C++ or IDL keywords (#2608, #2665, #2668)
- CMake Module:
  - Fix an issue where a type support library's export header was expected to exist before it was created (#2495)
  - Use `CMAKE_CXX_COMPILER` as the preprocessor for `opendds_idl` and `tao_idl` so a compiler is no longer required on the path. (#2503)
  - Fix compatibility with CMake 3.3 (#2562)
  - Subsequent calls to `find_package(OpenDDS)` no longer cause a fatal error (#2616)
    - NOTE: `OPENDDS_ALLOW_ENV_CHANGE` optionally allowed this before, so it is no longer needed and has been removed.

### Notes:
- `OPENDDS_VERSION` and other version indicators now includes the ".0" at the end for minor releases like this one. (#2563)
  - NOTE: Release archive filenames and Git tags will retain the old version pattern for now.
- CMake Module: `CMAKE_CXX_STANDARD` will no longer be set on Unix platforms. This will have to be correctly set by the user (#2616)

## Version 3.16 of OpenDDS
OpenDDS 3.16 was released on Jan 27 2021.

### Additions:
- XTypes (#1633)
  - Initial implementation of the OMG DDS XTypes version 1.3 specification
  - Allows different IDL definitions to be used in the same topics and for
    these definitions to evolve while remaining compatible
  - Includes new RTPS discovery options, QoS policies, `opendds_idl` options, and
    IDL annotations
  - See the new "XTypes" chapter in the Developer's Guide for more information
- Added new version macros to `dds/Version.h` (#2333)
  - NOTE: Version macros starting with `DDS_` have been deprecated and will be
    removed in OpenDDS 4.0.
- Configure Script:
  - Added `--doc-group3` option for using DOC Group ACE7/TAO3 (#2336)
  - Added `--workspace` option for using a custom MPC workspace file (#2262)
- Android:
  - Support for adapting to network changes in Android apps targeting API 30+ (#2237)
  - Support for building with the Android NDK directly (Only supported with
    ACE7/TAO3) (#2296)
  - See `docs/android.md` for more information
- RTPS performance improvements (#2325)

### Fixes:
- Fixed port in RTPS discovery `spdp_local_address` configuration being ignored (#2272)
- Fixed Participant Location Built-in Topic Updates being ignored (#2255)
- Fixed Internal Thread Status Built-in Topic Updates being ignored (#2247)
  - NOTE: The IDL of the topic has changed.

### Notes:
- For the `rtps_udp` transport, the default encoding of DataWriters changed
  from classic CDR to XCDR2. To maintain interoperability with pre-3.16 OpenDDS
  and other DDS implementations, the first element of `representation.value` of
  `DataWriterQos` must be set to `DDS::XCDR_DATA_REPRESENTATION` or the
  non-OpenDDS 3.16 DataReader must be set up with
  `DDS::XCDR2_DATA_REPRESENTATION` if supported. DataReaders will continue to
  be interoperable by default.
- Removed `max_bundle_size` `rtps_udp` transport option (#2249)
- Replaced old performance-tests/bench with new Bench 2 framework (#2340, #2346)

## Version 3.15 of OpenDDS
OpenDDS 3.15 was released on Dec 22 2020.

### Additions:
- Scalability and performance improvements (#1525, #1610, #1616, #1662, #1792, #1927)
- Support for dynamic configuration of discovery and transport from config file templates (#1764)
- Some forms of IDL4 Anonymous Types are supported, see Developer's Guide (#1754)
- Added the Observer interface, which allows untyped access to data samples (#1851)
- Built-In Topics with RTPS Discovery support disconnect/reconnect cycles (#1924)
  - This feature required adopting the upcoming DDS spec (1.5) change to BuiltinTopicKey_t: it is now based on a 16-byte opaque identifier.
- Added an OpenDDS-specific Built-In Topic for internal thread status reporting (#1906)
- Added an option to omit DomainParticipant's USER_DATA QoS from in-the-clear messages when security is enabled (#2066)
- Added options to the CMake module, see `docs/cmake.md` (#2075)

### Platform Support and Dependencies:
- Improved Android support (#1634, #2171)
- Improved IPv6 support (#1639)
- The only DOCGroup ACE/TAO versions supported are the current releases from the 6.x/2.x series (#2070)
- Compatibility with Wireshark 3.4 (#2076)

### Fixes:
- Fixed bugs in RtpsRelay/ICE/STUN (#1595, #1605, #1603, #1628, #1625, #1636)
- Fixed some rtps_udp fragmentation issues (#1643, #1800, #1884)
- Fixed an rtps_udp protocol issue (#1654)
- Fixed bug with wrong status mask used for publication matched event (#1659)
- Fixed a bug where SpdpLocalAddress was parsed incorrectly (#1743)
- Improve efficiency of waiting on pending writes (#1831)
- Reduced the chances for GUID collision in RTPS Discovery multi-domain processes (#2107)
- Explicit initialization of reliable RTPS readers to more closely follow DDS spec (#2146)

### Notes:
- Passing C++ source files to the `OPENDDS_TARGET_SOURCES` macro in the CMake module is now deprecated (#1741)

## Version 3.14.1 of OpenDDS
OpenDDS 3.14.1 was released on Nov 20 2020.

### Fixes:
- Improved robustness when using multiple secure participants in the same process (#1593)
- Content filter fix for instance registration with non-key filters (#1596)
- Prevent Potential Infinite Processing Loop in ReactorInterceptor (#1598)
- Android platform improvements (#1626)
- Network Config Modifier bugfix (#1648)
- Fix deadlock in OfferedDeadlineWatchdog (#1567)
- IDL-to-C++11: corrected mapping of enum constants when enum is in a module (#1661)
- IDL-to-C++11: fix for enum-discriminated unions (#1950)
- Fixed a corner case for IDL union code generation in Java (#1671, #1676)
- Fixed Java code generation when an included IDL file has @topic (#1695)
- Correctly handle duplicate underlying array types within idl2jni (#1780)
- Participants can reauthenticate and exchange data after network partition (#1723)
- DCPSDefaultAddress parsing and integration with NetworkConfigMonitor (#1727, #1752, #2021)
- Security: checking permissions based on Partition QoS (#1733)
- Allow Built-in Security Plugin to be Reloaded in a Static Build (#1737)
- Prevent invalid access in TransportClient::PendingAssocTimer::ScheduleCommand during shutdown (#1811)
- Additional validity check for submessage parsing (#1844)
- Reader Data Lifecycle QoS configurability for Built-In Topics (#1940)
- Fix NetworkInterface interaction with MulticastInterface addresses (#1956)
- Fixed loopback interface multicast joins (#1964)
- Fixed usage of netlink sockets for LinuxNetworkConfigMonitor (#1985)
- Fixed bug in zero-copy sequences that grow from a nonzero length (#2039)
- CMake Module:
  - Fixed `OPENDDS_TARGET_SOURCES` setting global include paths. (#1741)
  - Fixed situations requiring C++ source files to be passed to
    `OPENDDS_TARGET_SOURCES`. (#1741)

### Additions:
- Support for the C++11 mapping in the CMake module. `-Lc++11` can now be
  passed with `OPENDDS_IDL_OPTIONS` in `OPENDDS_TARGET_SOURCES`. (#1728, #1736)

## Version 3.14 of OpenDDS
OpenDDS 3.14 was released on Mar  5 2020.

### Additions:
- XTypes IDL annotations for topic types, Union topic types (#1067, #1422):
  - `#pragma DCPS_DATA_TYPE` and `#pragma DCPS_DATA_KEY` are now deprecated in
    favor of the `@topic` and `@key` IDL annotations.
  - Like structures, unions can now be used to define a topic.
  - See section 2.1.1 of the OpenDDS 3.14 Developer's Guide for more
    information on both of these features.
  - See `docs/migrating_to_topic_type_annotations.md` for a guide on how to
    migrate existing IDL to use topic type annotations.
- Added a C++11 mode to opendds_idl's code generation (#954, #1030, #1379)
- RtpsRelay, a server that assists with peer-based discovery on the internet, see the "Internet-Enabled RTPS" Chapter in the Developer's Guide (#1057, #1068, #1286, #1341)
- Support for IETF ICE for NAT firewall traversal, see the "Internet-Enabled RTPS" Chapter in the Developer's Guide (#1069)
- Dynamic network interface changes on supported platforms (#1365, #1551)
- An OpenDDS-specific Built-In Topic to report network location/connection details (#1389)
- Performance improvements to RTPS Discovery and the RTPS_UDP transport (#1045, #1177, #1138, #1202, #1251, #1260, #1262, #1265, #1324, #1402)
- CMake package for building applications that use OpenDDS, see `docs/cmake.md` (#981)
- Query Condition and Content-Filtered Topic can filter dispose/unregister messages (#900)
- Support for publishing using the [Node.js module](https://www.npmjs.com/package/opendds) with V8 (#1065)
- opendds_idl can generate code to convert IDL structures to RapidJSON (#1097, #1254)
- Full-message protection (RTPS Protection) in DDS Security (#1280)
- RTPS protocol version 2.4 (#1367, #1374, #1364, #1359, #1404, #1381, #1518, #1522, #1530, #1540)
- TCP transport: configurable connection timeout (#1493)
- A new benchmarking and performance analysis tool in `performance-tests/bench_2` (#1546)

### Platform Support and Dependencies:
- Support for Java Development Kit up to version 12 (#1137)
- Monitor GUI and the ishapes example now use Qt5, see `docs/qt.md` (#929, #932, #1083)
- Improved Android support, see `docs/android.md` (#1066, #1446)
- iOS support (#1535, #1545, #1551)
- Updated dissector to work with Wireshark 3 (#1080)

### Fixes:
- DDS Security improvements (#1310, #1482, #1531)
- Java API can now be used on Android (#1156)
- Support equals() and hashCode() in Java (#1331)
- Improved Java bindings builds (#1146, #1157, #1160, #1167)
- InconsistentTopicStatus support in RTPS Discovery (#1158, #1164)
- Presentation QoS coherent_access (#1094)
- RTPS_UDP transport supports combination of best effort and reliable readers of the same writer (#1449)
- Improved support for fragmented data (#1474, #1547)
- Topics need to be enabled to use with DataReader/Writer (#1193)
- TCP Reconnect (#1273, #1464, #1487, #1497, #1501, #1506, #1519, #1523, #1526)
- Shared memory transport improvements (#1301)
- GuardCondition _narrow (#1407)
- "make install" with DESTDIR (#1429, #1440)
- Support for multiple transport instances in the same transport configuration (#1465)
- The reliability QoS for DataWriters and Topics is now immutable, matching the DDS 1.4 spec (#1584)

### Notes:
- The configure script now defaults to not including tests (#1287)
- Removed obsolete `-Gws` option in `opendds_idl`. This option produced sample
  descriptions for the Wireshark dissector before OpenDDS v3.7. (#966, #1031)

## Version 3.13.3 of OpenDDS
Released Fri Oct 11 16:13:35 UTC 2019

### Fixes:
- Updated IDL V8 generation to use decimal strings (#1055)
- Updated Dissector for Wireshark 3.0 (#1080)
- Added support for Visual Studio 2019 (#1053)
- .NET compatibility (#1096)
- Security: improved support for DH keys (#1092)
- Security: general updates (#1091, #1101, #1118)
- GoogleTest version update (#1112, #1115)
- Improved performance of GUID comparison and lookup (#1128, #1133)
- Fixed Monitor library interaction with DomainParticipant (#1132)
- Configure script MSVC version detection (#1141)
- Security with some submessages encoded and some plain (#1166)
- Receive Strategy buffer management (#1192)
- Error check in TcpTransport::configure_i (#1209)
- Service Participant, Reactors, and signals (#1206, #1215, #1231)
- Modeling SDK Eclipse plugins updated to latest Eclipse (#1222)
- Secure discovery for unregister/dispose (#1225, #1227, #1232)
- InstanceState and reactor interceptor with reader data lifecycle (#1237, #1248)
- Serializer: input validity check when aligning (#1239)
- Transport framework improvements (#1249)
- Use monotonic time for relative timeouts on platforms that support it (#1272)
- SPDP: start counter at a random value and detect bad sequence numbers (#1274)

## Version 3.13.2 of OpenDDS

### Fixes:
- Service Participant, Transport Registry, RTPS libs updated to support certain Restart scenarios (#1081)
- Wrong entity_refs_ counter when deleting data reader in the TopicDescriptionImpl (#936)
- Add an include required for std::back_inserter (#965)
- DDS Security on VxWorks7 (#968)
- Fix unregister with nil handle (#1064)
- Install with java: Fix classpath for i2jrt.jar and i2jrt_compact.jar in .mpbs (#1079)

## Version 3.13.1 of OpenDDS

### Fixes:
- rtps_udp: enhanced generation of gaps for durable data (#1001)
- rtps_udp transport: improved handling of socket errors (#1002)
- Fixed a bug in contains_entity for DataReaders (#944)
- Fixed set_qos method for not enabled DataWriters and DataReaders (#955)
- Fixed requiring Conditions to be cleaned up in DataReaders (#958)
- Fixed a locking issue in transport with Security enabled (#933)
- Fixed total_count fields in on Offered/RequestedDeadlineMissed (#969)
- Security: Fixing uninitialized values reported by valgrind
- Support static builds with DDS Security enabled (#967)
- Fixing build when no-builtin-topic and security flags are both configured
- Configure: fixed detection of MSVC compiler versions
- Configure on Windows: allow Perl to be located in a directory with spaces
- Configure: follow redirects if using curl to download (#1025)
- Configure: Android support (#964)
- Configure: added for --host-tools option (part of #968)
- Make install awareness of user_macros.GNU and improved Java bindings support (#1022)

## Version 3.13 of OpenDDS

### Additions:
- Includes a beta implementation of the OMG DDS Security 1.1 specification
- Monitor library can be enabled with -DCPSMonitor 1 or ini file
- Updated Wireshark dissector now supports Wireshark version 2.x
- MultiTopic: use Topic's QoS when creating constituent data readers

### Fixes:
- Memory management improvements
- Command-line argument -DCPSRTISerialization takes a 0/1 parameter
- Further refined fix for RtpsUdpDataLink::remove_sample locking
- Improved Java bindings build process when using GNU Make
- RTPS interoperability fixes from testing at OMG conferences
- OpenDDS can be completely shut down and restarted within a process
- Improved code generation for IDL unions, including in Javascript/V8
- Fix for in-process messaging in FACE TSS (PR #819)
- Fix for ReadCondition leak in OpenDDS::FaceTSS::receive_message (PR #832)
- TCP reconnect enhancements
- Removed unused sequence number tracking in DataReaderImpl
- Fixed a memory leak in content filtering on the subscriber side
- rtps_udp transport: improved handling of socket errors
- RTPS discovery: avoid skipping sequence numbers in SEDP
- InfoRepo: improved persistence with Built-in Topics

### Notes:
- The contrib directory, which contained unmaintained code, was removed

## Version 3.12 of OpenDDS

### Fixes:
- RtpsUdpDataLink::remove_sample locking
- track latency only when needed for LatencyBudget QoS or statistics
- corrected counters for sample rejected/lost liveliness lost total_count_change
- get_key_value() corrected return value for errors
- setting DCPSBitTransportPort without DCPSBitTransportIPAddress had no effect
- writer side association wasn't removed after the the reader had unsubscribed
- memory leaks
- issue with unregistered instances when deleting DataWriter
- problem with multiple transport instances in a single transport config
- EntityFactory QoS didn't enable child objects when the factory was enabled

### Notes:
- configure supports ACE+TAO from DOCGroup repository as an option
- configure improvements for using external ACE+TAO, cross-compiling on Windows
- coverity fixes
- improved Bench performance test
- Docker Hub now has an OpenDDS docker image

## Version 3.11 of OpenDDS

### Additions:
- Support for Visual Studio 2017
- Content-filter expressions can now use 64-bit integer literals
- tcp transport has a new wait_for_acknowledgements implementation
- DataWriter's HISTORY QoS processing now allows replacing old samples with new ones without blocking

### Fixes:
- Improved robustness of DEADLINE QoS processing
- Uses of content-filter expressions are now checked for the correct number of parameters
- Fixed versioned namespace support
- Improved support for IPv6
- Improved robustness of rtps_udp transport, especially when used with static discovery
- Use of the constant PARTICIPANT_QOS_DEFAULT no longer initializes the domain participant factory
- Bug fixes in the OpenDDS Wireshark dissector (for sample dissection)

### Notes:
- The QoS XML Handler library is now decoupled from DDS4CCM, it requires xerces

## Version 3.10 of OpenDDS

### Additions:
- Added support for versioned namespaces
- Reworked TypeSupport implementation in order to reduce exposure of internal headers to user code
- Added `read/take_instance_w_condition` (not in DDS spec)
- Time Based Filter QoS: fixed GitHub issue #268, samples can now be held and delivered after the timeout
- C\++11 updates to the ishapes example: make use of C++11 `shared_ptr` and `to_string` instead of using boost
- When C++11 is enabled, use noexcept(false) where necessary
- Extended TypeSupport to allow unregistering of types from a domain participant (not in DDS spec)
- RtpsDiscovery: allow config to specify which interface's MAC addr is used in GUIDs
- Wireshark dissector updates: support for more IDL constructs in data sample dissection

### Fixes:
- Liveliness QoS: fixed incorrect "liveliness lost" for automatic liveliness with sporadic writers
- Fixed RTPS ParticipantMessageData entityIds used by automatic and by-participant liveliness
- Fixed make install problem when DESTDIR is specified
- Allow fallback to next transport implementation when active side fails to connect using the first one
- Updated `TypeSupport::get_type_name()` to match the DDS spec

### Stability Improvements:
- Fixed many issues included in recent Coverity Scan defect reports
- Fixed a few reference counting issues in internal classes

### Notes:
- This is the final version we will test with TAO 2.0a, please upgrade to a newer TAO (see README.md)

## Version 3.9 of OpenDDS

- Updated how DataWriter QoS is interpreted by internal data structures:
  - RESOURCE\_LIMITS.max\_samples\_per\_instance controls total samples that can be
    stored per instance, independent of HISTORY
  - HISTORY.depth controls number of samples (per instance) that will be made
    available to late-joining readers if DURABILITY is enabled
    - KEEP\_ALL history uses max\_samples\_per\_instance as its depth
  - WriteDataContainer is more eager to remove samples that are no longer needed
  - WriteDataContainer will not remove samples that are required to implement
    DURABILITY, hence if RELIABILITY is enabled this can block a write() just
    like other "no resource available" scenarios

- Fixed an RTPS interoperability issue with the new ParticipantMessageData
  messages (used for liveliness)

- Enhanced RTPS support for DURABILITY QoS enabling faster reader/writer
  associations when DURABILITY is in use (set to TRANSIENT\_LOCAL)

- RTPS Discovery has a new option "SpdpLocalAddress" which can be used to
  bind SPDP's socket to a particular network interface

- InfoRepo discovery will use TAO's BiDir GIOP feature to reduce number
  of sockets needed (disable with -DCPSBidirGIOP 0)

- Intermediate Type Language (itl), a helper library used by the OpenDDS
  wireshark dissector, is now included in the source tree in
  tools/IntermediateTypeLang.  itl depends on the 3rd-pary lib rapidjson.
  When running the configure script, use --rapidjson=<location>

- Corrected makefile generation for Java bindings with IDL bounded strings

- Fixed a bug where some header files would be missing from "make install"

- "make install" now works with Java bindings

- Configure script: now supports FreeBSD, Mac OS X El Capitan,
  and cross-compiles for Linux targets (Raspberry Pi and Intel Edison tested).
  The configure script attempts to find the JDK if invoked with --java.

- cross-compilation now works with Java bindings, including use of JRE compact1



## Version 3.8 of OpenDDS

- Improved support for Safety Profile

- OpenDDS multicast transport (reliable mode) now guarantees in-order delivery

- Added a "default address" configuration parameter that sets an overall default
  for binding to a specific network interface

- Fixed bugs in transport framework, udp transport, InfoRepo discovery, static
  discovery, and the Liveliness and Durability QoS policies


## Version 3.7 of OpenDDS

### Additions:
- Implements FACE Transport Services API v2.1, FACE safety base and
  FACE safety extended profiles (Future Airborne Capability Environment).
- Implements DDS 1.4 and RTPS 2.2.
- Support allocations from memory pool in safety profile builds.  Introduced
  standard library containers and strings, as well as TAO sequences that
  allocate from this pool.
- To support FACE TS, the IDL struct DDS::SampleInfo has a new field
  opendds\_reserved\_publication\_seq as an extension to the DDS specification.
- Updated opendds\_idl for FACE support, moving some of the code-generation
  from tao\_idl to opendds\_idl when targeting FACE TS.
- Support IDL fixed type inside of DCPS\_DATA\_TYPE (used with FACE TS).
- Type-specific DataWriterImpl and DataReaderImpl are now templates.  Code
  generation now introduces a typedef of these.
- Content filtering now supports modulus (MOD) operator as an extension.
- Added a static (configuration-based) discovery mechanism.
- RTPS Discovery is now supported when OpenDDS is built without built-in topics.
- RTPS Discovery has a new configuration parameter SedpLocalAddress which
  configures the rtps\_udp transport used internally by discovery in the same way
  that local\_address configures a user-created rtps\_udp transport instance.
- Support non-default liveliness QOS in rtps\_udp transport.
- Support wait\_for\_acknowledgements in rtps\_udp transport.
- Support command line option -DCPSRTISerialization when integrating with RTI
  DDS using RTPS, to account for a different serialization algorithm.
- Configure script handles some cross-compile builds and safety profile.
- Support for new Visual Studio compilers (vc11, vc12, and vc14).
- Support for clang builds on Mac OS X.
- Removed support for old GCC compilers (<= 3.3).
- opendds\_idl command-line option -Gitl is a replacement for -Gws.  Wireshark
  dissector now reads ITL files, rather than .ini files.

### Fixes:
- Fixed many tests for minimum profile builds.
- Enforced correct behavior of a reliable data writer when history QoS
  is set to KEEP\_LAST with depth=1.
- opendds\_idl can now be specified in user\_macros.GNU instead of always
  assuming it is in $DDS\_ROOT/bin (for -type gnuace builds).
- Fixed initial IPv6 support in windows builds.
- Fixed disassociate handling of local entities on loopback interface.
- Corrected wait\_for\_acknowedgements for non-reliable writers to return
  success immediately.
- Allow disassociating readers to finish processing messages from active writer
  before removing.
- Remove TcpDataLink from DataLinkSet when connect() fails.  Previously, the
  datalink would remain and would be seen as a fully-connected datalink by new
  associations.
- DCPSTransportDebugLevel 1 messages are now association-oriented.
- Fixed durable resend out-of-order handling for rtps\_udp transport.
- Fixed handling of acknowledgements during shutdown of rtps\_udp data link.
- RTPS Discovery now ignores 'RTPX' messages seen during RTI integration.
- Dissection of unions in wireshark dissector (requires ITL).
- Corrected reference counting scheme for Recorder and Replayer objects:
  the reference-counted handle types changed from \_rch to \_var.

### Notes:
- OCI no longer builds with vc71, vc8, and GCC 4.1.1.  If you require support
  of these older platforms contact sales@ociweb.com.
- The project repository is now at https://github.com/objectcomputing/OpenDDS


## Version 3.6 of OpenDDS

### Notes:
- The discovery framework of OpenDDS has been refactored to be more
  asynchronous.  This should make discovery faster and more reliable
  for both publishing and subscribing clients, regardless of the
  discovery mechanism used (RTPS or InfoRepo).

- DataWriters now release locks more quickly than before. This allows the
  transport to be available to more threads when compared to 3.5.1.

- Improved DDS specification compliance with regards to reliability,
  resource limits, and history qos settings.  Specifically, reliable
  data writers may block for max\_blocking\_time and potentially return
  DDS::RETCODE\_TIMEOUT in situations where they would have simply
  written the data in older version of OpenDDS.  The new behavior
  is required by the DDS specification, see section 2.2.2.4.2.11
  of the version 1.4 specification for details.  This change affects
  various operations of the data writer interface including the
  write and register operations.

### Additions:
- The wireshark dissector now supports wireshark versions 1.8.x, 1.10.x,
  1.12.x, and 1.99.1.

- The modeling framework now support Eclipse 4.4 (Luna) and GMF 3.1.x

- Added a public\_address option for the tcp transport.  This option
  allows a tcp transport instance to listen on one address (local\_address)
  while advertising another address (public\_address) to discovery.
  This feature was used to allow a proxy process between the subscriber
  and publisher in the TcpReconnect test, but may also be useful in
  other deployment scenarios, especially using OpenDDS through a firewall.

### Fixes:
- There were a number of concurrency and thread utilization improvements.
  These changes fixed a number of threading issues as well as improving
  the efficiency of publication.

- Fixed some issues with RTPS discovery.

- Fixed a number of issues related to the reconnect functionality of
  the tcp transport.

- Fixed some bugs in the OpenDDS IPv6 support.

- Eliminate duplicate samples received during durable resend.

- Fixed memory leak at shutdown time in modeling library.

### Tests:
- Many updates to make test results more complete and deterministic.

- Added a TcpReconnect test that exercised the ability of the tcp
  transport to seamlessly reconnect OpenDDS clients when the transport
  layer drops a connection.

- Added a WriteDataContainer unit test to verify data writer memory
  management compliance with the DDS specification.

- Added a PubScalability test that was used to test association and
  publications with large numbers of subscribers.

- Added a packet reassembly unit test.


## Version 3.5.1 of OpenDDS

### Notes:

  - Due to addition control messages in the 3.5.1 release, mixing 3.5.0
  and 3.5.1 releases should work properly, but the 3.5.0 data readers can emit
  the following error message when associating with a durable 3.5.1 data
  writer:
    ERROR: DataReaderImpl::data\_received unexpected message\_id = 11
    Upgrade all endpoints to 3.5.1 to remove this error message.

### Additions:

- Support later (>= 4.7) versions of GCC compilers, and later (>= 2.0a)
  builds of TAO. Configure script now downloads 2.2a by default.

- Added IDL compiler support for typedef of string fields within unions.
  Added Java IDL compiler support for struct forward declarations.

- Updated UML design diagrams to reflect current code base.

### Fixes:

- DCPSInfoRepo no longer informs a subscriber about a crashed or killed
  publisher.  This made associations of current publishers and subscribers
  delayed until timeout was reached.

- Fixed deadlock condition in send\_delayed\_notifications() resulting from
  multiple datawriters.

- Fixed deadlock in DataLinkSet::send\_control().

- Fixed deadlock in WaitSet::wait() and DataReaderImpl::data\_received().

- Fixed multicast transport with multiple participants in a single process.

- Fixed parsing of -ReassociateDelay argument by DCPSInfoRepo.

- Fixed crash of long-lived zero-copy sequence when it is destroyed and
  crash of zero-copy sequence accessing released instances.

- Fixed unprotected access to DataWriterImpl::reader\_info\_,  and
  TransportSendStrategy::pkt\_chain\_.

- Fixed multiple RTPS crashes when participant is being deleted.

- Fixed RTPS crash when a data reader is being deleted.

- Fixed problem for non-unique repo ids for multicast when multiple
  (non-federated) DCPSInfoRepos are used on the same network.

- Fixed crash caused by back-pressure in transport causing the most recent
  sample for an instance to be dropped.

- Fixed error in reconstruction logic for fragmentation of udp and multicast
  transport packets.

- Fixed PublisherImpl and SubscriberImpl to properly set a DataWriterImpl
  or DataReaderImpl entity's deleted flag during deletion to allow
  association checks to properly identify entities that are being deleted and
  not proceed in association.

- Fixed problem for persisted DCPSInfoRepo where persisted participants
  were never dissociating.

- Fixed activity improperly occuring when a partipant is being deleted
  that caused pure virtual function calls. In one case, waiting now takes
  place during deletion of a data writer until all control messages sent during
  unregistration of instances are account for. In another case fixed so
  TransportSendControlElement will delete itself before it reports to the listener
  that the message has been delivered/dropped.

### Tests:

- Many updates to make test results more deterministic.

- Added Reliability test.

- Added ManyToMany test to test associations with additional participants,
  publishers, subcribers, data readers and data writers.

- Added PersistentInfoRepo test.

- Restored thrasher medium and high test cases.

- Rewrite Priority test to make it verify proper QOS functionality.

- Rewrite LargeSample test to make it verify message contents are as expected.


## Version 3.5 of OpenDDS

- Updates to RTPS support resulting from both interoperability
  testing (March 2013 OMG meeting) and user feedback.

- Fixed a bug in the DataReader relating to the Deadline timer.

- Generated TypeSupportImpl classes now contain nested typedefs that
  facilitate programming with C++ templates.
  See tests/DCPS/ManyTopicTest for an example of usage.

- Added config options to bind RTPS-related multicast sockets to
  specific network interfaces.  See the ChangeLog for details.

- Fixed an opendds\_idl code generated bug when typedefs of basic
  types are used as fields of structs.

- Corrected a number of other bugs related to discovery and scaling.


## Version 3.4.1 of OpenDDS

- Added a new option to opendds\_idl, -Wb,v8, which generates type support
  for copying DCPS structs from C++ objects to JavaScript objects -- requires
  the V8 JavaScript engine.  See https://npmjs.org/package/opendds for OpenDDS
  integration with Node.js.

- Fixed a bug in serialization with misaligned reads.  It only impacts
  certain platforms with strict alignment requirements such as SPARC/SunCC.

- Clang 3.2 is now a supported compiler.

- Fixed a bug in the rtps\_udp transport, in certain cases an invalid Gap
  submessage was sent which can result in data samples not being received.


## Version 3.4 of OpenDDS

- Added new OpenDDS-specific APIs for sending and receiving untyped data,
  (does not require code generation from IDL data structures).  See the
  Recorder and Replayer classes and the test in tests/DCPS/RecorderReplayer.

- Implemented the ability to send fragmented data with the rtps\_udp transport.

- Fixed a bug in copy\_from\_topic\_qos(): the Ownership policy is now copied.

- The optimization of publisher-side content filtering now applies to durable
  data in addition to newly written data samples.

- As with versions before 3.2, the DCPSInfoRepo object reference is allowed to
  fail to resolve.  If it fails, the current operation can be re-tried at a
  later time when the DCPSInfoRepo server is available.

- Added a new option for per-domain default transport configurations.

- Corrected IDL string constants for QoS policy names which were wrong in the
  DDS spec (GROUPDATA and TRANSPORTPRIORITY ...\_QOS\_POLICY\_NAME).  These are
  not used anywhere in OpenDDS.


## Version 3.3 of OpenDDS

- If an instance of a transport can't be set up, an exception is thrown so
  that different configuration parameters can be attempted by the user.

- Corrected the mapping of Priority QoS to DiffServ CodePoint DS subfield.

- For thread-per-connection send, if no explicit scheduling policy has been
  configured, OpenDDS will now inherit the current thread's policy/priority.

- Fixed a possible deadlock of RTPS discovery on Windows.

- Added non-blocking I/O setting to tcp sockets, VxWorks 6.4 required it.

- Fixed various bugs in deadline and ownership QoS.

- Improved multicast transport's robustness during handshaking when many
  connections are set up at the same time, and also allow for multicast
  to skip over received datagrams that don't have the expected header values.

- Multicast transport configuration can now specify a local network interface
  which will be used to join the multicast group.

- The support for the generation of the DDS4CCM needed LEM library has been
  moved to CIAO DDS4CCM. This removed the optional dependency on CIAO.


## Version 3.2 of OpenDDS

- Added a new transport type: Shared Memory
  Use shmem as the short name (in place of "tcp", "udp", "multicast", etc.).
  See dds/DCPS/transport/shmem/ShmemInst.h for configurable parameters.

- The udp transport now supports setting IP DSCP (DiffServ CodePoint) based on
  the writer's TRANSPORT\_PRIORITY QoS value.

- Fixed bugs in udp and multicast transports, including reassembly of fragments.

- Made several changes in order to support CIAO 1.1.2 with DDS4CCM. From
  this version DDS4CCM has support for OpenDDS as DDS vendor. Check the CIAO
  release notes for details on what has been ported.

- Added new QOS\_XML library with which QoS settings can be done through an XML
  file. Used at this moment by the CIAO DDS4CCM implementation.

- Implemented rejection of samples due to exceeding max\_instances and
  max\_samples.

- Made the RTPS discovery and transport code more robust.

- Refactored InfoRepo-based discovery into its own library. This reduces the
  dependency on TAO such that certain TAO libraries will no longer be loaded
  unless they are needed for InfoRepo-based discovery.

- For IDL files that only contain local interfaces, the generation of
  server-side TAO code was suppressed. The suppression applies to DdsDcps*.idl.
  This means, for example, that code that was including DdsDcpsSubscriptionS.h
  needs to be changed to include DdsDcpsSubscriptionC.h.

- To reduce library size, OpenDDS can now be conditionally compiled to exclude
  profiles discussed in the Compliance section of the DDS spec. See
  section 1.3.3 in the Developer's Guide for more information.


## Version 3.1 of OpenDDS

- This release includes the initial implementation of DDS Interoperability
  in OpenDDS, using the DDS-RTPS spec v2.1 from the OMG (formal/2010-11-01).

  RTPS support in OpenDDS consists of two main features:

    - A pluggable transport implementation, known as "rtps\_udp" because it
      implements the UDP PSM of the DDS-RTPS spec.  This is a peer of the
      existing OpenDDS-native transports: "tcp", "udp", and "multicast".

    - A new discovery mechanism for RTPS's distributed discovery.  This can
      replace the DCPSInfoRepo in existing OpenDDS deployments.

  Neither of these features is enabled by default.  See the OpenDDS Developer's
  Guide chapter 7 for configuration details.  Also, note that not every OpenDDS
  feature (for example, certain QoS values) is supported with RTPS in the
  initial implementation.  These exceptions are documented in the Developer's
  Guide sections 7.3.3 and 7.4.5.5.

- Changed set\_qos() of DataWriter, DataReader, Publisher and Subscriber so
  when provided a QoS value incompatible with an existing association, that the
  value will be changed, association will be broken, and RETCODE\_OK returned.
  Previously, if any association would be broken, no change would take place
  and false would be returned.  New version is compatible with DDS spec.

- OpenDDS udp transport enhancements:
    - Added send\_buffer\_size and rcv\_buffer\_size parameters to the udp
      transport configuration.
    - The default local address will use DNS host names instead of IP
      addresses.
    - Added support for IPv6 when ACE is built with IPv6 support.

- OpenDDS multicast transport enhancements:
    - Added a configuration parameter "async\_send" (defaults to false)
      that will send multicast datagrams using async I/O if supported
      by the platform.  As of now this is only implemented on Windows.
      It could be extended to Unix aio\_*() functions in theory, but these
      are generally not preferred and the regular socket functions are
      sufficiently fast.

- Removed DataReaderQosExt from DdsDcpsSubscriptionExt.idl.  This was only
  being used to provide a non-standard-compliant backwards-compatibility
  setting to get the DURABILITY QoS behavior matching that of OpenDDS v1.2
  and earlier.  It was not being used in any OpenDDS code.


## Version 3.0.1 of OpenDDS

- The DCPSInfoRepo reassociates Built in Topic connections for existing
  datareaders and datawriters when restarted from persistence.

- The opendds\_idl compiler will now print a warning about not including TAO's
  orb.idl file when a file named orb.idl is included.

- Fixed a bug where the timeout for passive\_connect\_duration was ignored.

- Fixed multiple bugs in fragmentation/reassembly used for udp and multicast.

- Fixed multicast loopback and session re-use problems.

- Fixed a bug with memory management for the TransportCustomizedElement
  used in publisher-side content filtering.

- New example Messenger.minimal - which is like messenger, but streamlined
  for new users to understand the whole easier.


## Version 3.0 of OpenDDS

- Transport configuration has undergone a major redesign and any existing
  transport application code or transport configuration files need to be
  updated.  See the Developer's Guide for details of the design.  See
  $DDS\_ROOT/docs/OpenDDS\_3.0\_Transition.txt for a description on how
  to migrate your applications to the OpenDDS 3.0 design.  As a part of
  this design OpenDDS gains the following capabilities:
    - Most applications can do all transport configuration via
      configuration files (no transport source code required).
    - Individual writers and readers can now support multiple
      transports.

- The simpleTcp transport was renamed to tcp (the directory containing
  its source code was also renamed).

- The udp transport no longer required a local\_address when being
  configured.  If not specified, the property defaults to a value
  selected by the operating system (similar to the tcp transport).

- Details of the OpenDDS Modeling SDK changes in this release are documented
  in the Eclipse-based help, see OpenDDS Modeling SDK Guide -> Getting
  Started -> Introduction to the OpenDDS Modeling SDK.

- First release of OpenDDS Real-Time Data (RTD) for Excel an Excel Add-in
  and RTD Server.  It allows visualization of an operating OpenDDS system
  from within Excel. It gives a tree view of a repository that mirrors the
  stand-alone OpenDDS Monitor application's tree view, but with the
  additional capabilities to automatically restart monitoring of a repository
  when a saved workbook is opened, monitoring multiple repositories
  simultaneously, and snapshot a repository monitor tree view.

- Wireshark dissector improvements include removal of the restriction
  that inforepo IOR be placed in a special file.  Dissector config
  files can now be generated by opendds\_idl.

- The monitor tool has a new view which is an alternate to the Graphviz
  view.  The Node view uses Qt gui elements to model the OpenDDS system.
  Users can manipulate Node view graphs before saving them to PNG files.

## NEWS for Previous Major Versions

- NEWS for OpenDDS release 2.X versions are archived in [docs/history/NEWS-2.md](docs/history/NEWS-2.md)
- NEWS for OpenDDS release 1.X versions are archived in [docs/history/NEWS-1.md](docs/history/NEWS-1.md)
- NEWS for OpenDDS release 0.X versions are archived in [docs/history/NEWS-0.md](docs/history/NEWS-0.md)
