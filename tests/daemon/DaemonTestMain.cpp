#include "FanControllerTest.h"
#include "PlatformDetectionTest.h"

#include <QCoreApplication>
#include <QTest>

// 同一测试二进制依次运行各测试类，保持既有 CTest 目标与数量不变。
int main(int argc, char *argv[]) {
  QCoreApplication application(argc, argv);
  int failures = 0;
  FanControllerTest controllerTests;
  failures |= QTest::qExec(&controllerTests, argc, argv);
  PlatformDetectionTest platformTests;
  failures |= QTest::qExec(&platformTests, argc, argv);
  return failures;
}
