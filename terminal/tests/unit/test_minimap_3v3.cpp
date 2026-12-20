#include "core/GameData.h"
#include "robomaster.pb.h"

#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest>

namespace {

QQuickItem *findItem(QQuickItem *root, const QString &objectName) {
  if (root->objectName() == objectName) {
    return root;
  }
  for (auto *child : root->childItems()) {
    if (auto *found = findItem(child, objectName)) {
      return found;
    }
  }
  return nullptr;
}

} // namespace

class TestMiniMap3v3 : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    Q_INIT_RESOURCE(qml);
    Q_INIT_RESOURCE(resources);
  }

  void cleanupTestCase() {
    Q_CLEANUP_RESOURCE(resources);
    Q_CLEANUP_RESOURCE(qml);
  }

  void onlyRmul3v3RobotsAreRendered() {
    GameData data;
    const QList<int> activeIds{1, 3, 7, 101, 103, 107};
    for (int robotId : activeIds) {
      robomaster::RobotPosition position;
      position.set_robot_id(robotId);
      position.set_x(6.0f);
      position.set_y(4.0f);
      position.set_yaw(90.0f);
      data.updateRobotPosition(position);
    }

    QQuickView view;
    view.rootContext()->setContextProperty("gameData", &data);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl("qrc:/qml/MiniMap.qml"));
    view.resize(540, 320);
    view.show();

    QTRY_COMPARE(view.status(), QQuickView::Ready);
    QVERIFY(findItem(view.rootObject(), "rmul3v3MiniMap"));
    for (int robotId : activeIds) {
      QVERIFY(findItem(view.rootObject(),
                       QStringLiteral("miniMapRobot%1").arg(robotId)));
    }
    for (int robotId : {2, 4, 6, 102, 104, 106}) {
      QVERIFY(!findItem(view.rootObject(),
                        QStringLiteral("miniMapRobot%1").arg(robotId)));
    }

    const QImage rendered = view.grabWindow();
    QVERIFY(!rendered.isNull());
    QCOMPARE(rendered.size(), QSize(540, 320));
  }
};

QTEST_MAIN(TestMiniMap3v3)
#include "test_minimap_3v3.moc"
