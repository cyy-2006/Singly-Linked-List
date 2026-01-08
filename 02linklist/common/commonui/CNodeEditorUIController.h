#pragma once

#include <QAction>
#include <QLabel>
#include <QSettings>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsItem>
#include <QTimer>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QStandardPaths>
#include <QMessageBox>
#include <QTextStream>
#include <QTextCodec>
#include <QDir>
#include <QFile>
#include <QCoreApplication>
#include <QTextBlock>
#include <QSlider>
#include <QLabel>
#include "chighlighter.h"

#include <slider2d.h>

#include <CSceneOptionsDialog.h>

class CMainWindow;

class CNodeEditorScene;
class CNodePort;
class CEditorView;

class IFileSerializer;

class CNodeEditorUIController : public QObject
{
	Q_OBJECT

public:
	CNodeEditorUIController(CMainWindow *parent);
	virtual ~CNodeEditorUIController();

	QSettings &getApplicationSettings() const;
	void doReadSettings(QSettings &settings);
	void doWriteSettings(QSettings &settings);

	bool loadFromFile(const QString &format, const QString &fileName, QString *lastError);
	bool saveToFile(const QString &format, const QString &fileName, QString *lastError);

	// callbacks
	void onNewDocumentCreated();
	void onDocumentLoaded(const QString &fileName);

	QString loadDefaultCodeFromResource(const QString &resourcePath); // 加载默认代码文件
	void startGDBProcess();											  // 启动GDB进程
	void highlightLine(int lineNum);								  // 高亮当前执行代码行
	void doVisualWork(QString output);								  // 执行可视化操作

	// protected API
protected:
	CNodeEditorScene *scene()
	{
		return m_editorScene;
	}

private Q_SLOTS:
	// tbd: move to export controller
	void exportFile();
	void exportPDF();
	void exportSVG();
	void exportDOT();
	bool importCSV(const QString &fileName, QString *lastError);

	void doBackup();

	void onNavigatorShown();

	void onSelectionChanged();
	void onSceneChanged();
	void onSceneHint(const QString &text);
	void onSceneStatusChanged(int status);
	void onSceneDoubleClicked(QGraphicsSceneMouseEvent *mouseEvent, QGraphicsItem *clickedItem);

	void sceneEditMode(QAction *);
	void onEditModeChanged(int mode);

	void onZoomChanged(double currentZoom);
	void zoom();
	void unzoom();
	void resetZoom();

	void sceneOptions();

	void showNodeIds(bool on);
	void showEdgeIds(bool on);

	void undo();
	void redo();

	void changeItemId();

	void addNodePort();
	void editNodePort();

	void factorNodes();

	void find();

	void onLayoutFinished();

	void onSpeedSliderChanged(int value);
	void updateSpeedDisplay(int intervalMs);

private:
	void createMenus();
	void createPanels();
	void createNavigator();

	void readDefaultSceneSettings();
	void writeDefaultSceneSettings();

	void updateSceneOptions();

	void updateActions();
	void updateFromActions();

	void editNodePort(CNodePort &port);

	// 编译程序
	void onClickBuildButton();
	// 走到起点
	void onClickGoToBeginButton();
	// 后退一步
	void onClickStepBackButton();
	// 运行按钮
	void onClickPlayButton();
	// 前进一步
	void onClickStepForwardButton();
	// 走到终点
	void onClickGoToEndButton();

private:
	CMainWindow *m_parent = nullptr;
	CNodeEditorScene *m_editorScene = nullptr;
	CEditorView *m_editorView = nullptr;
	QProcess *compilerProcess;				// 代码编译
	QProcess *gdbProcess;					// 代码调试
	CHighlighter *highlighter;              // 代码高亮
	QTimer *autoStepTimer;					// 自动单步执行定时器(自动运行)
	QTextEdit *m_codeEditorPanel = nullptr; // 代码编辑面板
	QPlainTextEdit *m_logOutputPanel;		// 日志输出面板

	class QSint::Slider2d *m_sliderView = nullptr;

	QLabel *m_statusLabel = nullptr;

	QMenu *m_viewMenu = nullptr;

	QAction *findAction = nullptr;

	QActionGroup *m_editModesGroup;
	QAction *modeDefaultAction;
	QAction *modeNodesAction;
	QAction *modeTransformAction;
	QAction *modeFactorAction;
	QAction *modeTreeAction;

	QAction *zoomAction;
	QAction *unzoomAction;
	QAction *resetZoomAction;
	QAction *resetZoomAction2;
	QAction *fitZoomAction;
	QAction *fitZoomSelectedAction;
	QAction *fitZoomBackAction;
	QAction *buildAction; // 编译按钮
	QAction *goToBeginAction;
	QAction *backAction;

	QAction *gridAction;
	QAction *gridSnapAction;
	QAction *actionShowLabels;
	QAction *m_actionShowNodeIds;
	QAction *m_actionShowEdgeIds;

	OptionsData m_optionsData;

	QTimer m_backupTimer;

	int playButtonFlag = 1;

	QSlider *m_speedSlider;
	QLabel *m_speedLabel;
	int m_stepInterval = 500; // 默认间隔500ms

#ifdef USE_OGDF
	class COGDFLayoutUIController *m_ogdfController = nullptr;
#endif

#ifdef USE_GVGRAPH
	class CGVGraphLayoutUIController *m_gvController = nullptr;
#endif

	class CColorSchemesUIController *m_schemesController = nullptr;

	class CImportExportUIController *m_ioController = nullptr;

	class CNodeEdgePropertiesUI *m_propertiesPanel = nullptr;
	class CCommutationTable *m_connectionsPanel = nullptr;
	class CClassAttributesEditorUI *m_defaultsPanel = nullptr;
	class CQuickHelpUI *m_quickHelpPanel = nullptr;
	class LinklistUI *m_linklistPanel = nullptr;
	class CDemo *m_demoPanel = nullptr;
	class painterDemo *m_painterDemo = nullptr;

	class CSearchDialog *m_searchDialog = nullptr;
};
