#ifndef TEST_DDS_DCPS_SECURITY_ACCESS_CONTROL_UTIL_H
#define TEST_DDS_DCPS_SECURITY_ACCESS_CONTROL_UTIL_H

#include <string>

namespace test {

inline std::string file_url(const std::string& path)
{
  std::string url = "file://";
  if (path.empty() || path[0] != '/') {
    url += '/';
  }
  for (size_t i = 0; i < path.size(); ++i) {
    url += path[i] == '\\' ? '/' : path[i];
  }
  return url;
}

}

#endif
