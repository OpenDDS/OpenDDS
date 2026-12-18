.. news-prs: 5217 5243 5308

.. news-start-section: Additions
- Added ``OpenDDS::XTypes::load_xml_type`` in :ghfile:`dds/DCPS/XTypes/XmlTypeProvider.h` to create a ``DynamicType`` from a DDS-XML type definition.

  - This is considered experimental, so it might change in future releases.
  - It's in the new ``OpenDDS_XTypes_Xml`` library, which is built when OpenDDS is built with Xerces (MPC: ``opendds_optional_xtypes_xml``, CMake: ``OpenDDS::XTypes_Xml``).
  - Bitmasks are appendable unless their ``extensibility`` is ``final``, and ``append`` is accepted as a spelling of ``appendable``.

.. news-end-section
