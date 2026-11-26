#include <iostream>

#include "version.hpp"

int main() {
  std::cout << "logstat " << logstat::version() << '\n';
  return 0;
}
