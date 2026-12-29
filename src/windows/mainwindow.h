#pragma once
#include "storage/repository.h"
#include "models/weathermodel.h"
#include "api/weatherclient.h"
#include "network/udpsync.h"
#include "widgets/chartwidget.h"
#include <QMainWindow>
#include <QSettings>
#include <QTimer>
#include <QThread>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QTableView>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QProgressBar>
#include <QPushButton>
#include <memory>

// Главное окно: связывает модель, формы, визуализацию и сервисы.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QString dataDir,QWidget *parent=nullptr);
    ~MainWindow() override;
    bool ready() const {return m_ready;}
    bool initializeDemo();
    bool backupNow();
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void buildUi();
    void setupActions();
    void refresh();
    void updateSummary();
    WeatherEntry selectedEntry() const;
    void addEntry();
    void editEntry();
    void deleteEntry();
    void saveEntry(WeatherEntry entry);
    void importFile();
    void exportFile(bool xml);
    void startImport(const QString &path);
    void showArchives();
    void showSettings();
    void showLan();
    void applyTheme(bool dark);
    void inform(const QString &message);
    void error(const QString &message);
    void reminder();
    QString m_dataDir;
    std::unique_ptr<DiaryRepository> m_repository;
    QSettings m_settings;
    WeatherModel *m_model=nullptr;
    WeatherFilter *m_filter=nullptr;
    WeatherClient *m_weather=nullptr;
    UdpSync *m_udp=nullptr;
    QTableView *m_table=nullptr;
    ChartWidget *m_chart=nullptr;
    LoadingSpinner *m_spinner=nullptr;
    QLineEdit *m_search=nullptr;
    QComboBox *m_condition=nullptr;
    QComboBox *m_city=nullptr;
    QLabel *m_stats=nullptr;
    QLabel *m_current=nullptr;
    QLabel *m_details=nullptr;
    QLabel *m_toast=nullptr;
    QProgressBar *m_progress=nullptr;
    QPushButton *m_getWeather=nullptr;
    QPushButton *m_addWeather=nullptr;
    QTimer m_autosave;
    QTimer m_reminder;
    QSystemTrayIcon *m_tray=nullptr;
    QPointer<QThread> m_importThread;
    WeatherEntry m_onlineEntry;
    bool m_ready=false;
    bool m_importing=false;
};
