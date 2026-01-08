#include <CNodeEditorUIController.h>
#include <CColorSchemesUIController.h>
#include <CSceneMenuUIController.h>
#include <CCommutationTable.h>
#include <CNodeEdgePropertiesUI.h>
#include <CClassAttributesEditorUI.h>
#include <CQuickHelpUI.h>
#include <LinklistUI.h>
#include <CExtListInputDialog.h>
#include <CNodesFactorDialog.h>
#include <CNodePortEditorDialog.h>
#include <CSearchDialog.h>

#ifdef USE_OGDF
#include <ogdf/COGDFLayoutUIController.h>
#include <ogdf/COGDFLayout.h>
#endif

#ifdef USE_GVGRAPH
#include <gvgraph/CGVGraphLayoutUIController.h>
#endif

#include <CImportExportUIController.h>

#include <CMainWindow.h>

#include <CNode.h>
#include <CEdge.h>
#include <CImageExport.h>
#include <CPDFExport.h>
#include <CFileSerializerXGR.h>
#include <CNodeEditorScene.h>
#include <CNodeSceneActions.h>
#include <CEditorSceneDefines.h>
#include <CEditorView.h>
#include <ISceneItemFactory.h>

#include <QMenuBar>
#include <QStatusBar>
#include <QDockWidget>
#include <QMenu>
#include <QToolButton>
#include <QWidgetAction>
#include <QResizeEvent>
#include <QDebug>
#include <QPixmapCache>
#include <QFileDialog>
#include <QTimer>
#include <QTextEdit>

CNodeEditorUIController::CNodeEditorUIController(CMainWindow *parent) : QObject(nullptr),
																		m_parent(parent)
{
	// create document
	m_editorScene = new CNodeEditorScene(parent);
	m_editorView = new CEditorView(m_editorScene, parent);
	parent->setCentralWidget(m_editorView);
	startGDBProcess(); // 启动GDB进程

	// connect scene
	connect(m_editorScene, &CEditorScene::sceneChanged, parent, &CMainWindow::onDocumentChanged);
	connect(m_editorScene, &CEditorScene::sceneChanged, this, &CNodeEditorUIController::onSceneChanged);
	connect(m_editorScene, &CEditorScene::selectionChanged, this, &CNodeEditorUIController::onSelectionChanged);

	connect(m_editorScene, &CEditorScene::infoStatusChanged, this, &CNodeEditorUIController::onSceneStatusChanged);
	connect(m_editorScene, &CNodeEditorScene::editModeChanged, this, &CNodeEditorUIController::onEditModeChanged);

	connect(m_editorScene, &CEditorScene::sceneDoubleClicked, this, &CNodeEditorUIController::onSceneDoubleClicked);

	CSceneMenuUIController *menuController = new CSceneMenuUIController(this);
	m_editorScene->setContextMenuController(menuController);

	// connect view
	connect(m_editorView, SIGNAL(scaleChanged(double)), this, SLOT(onZoomChanged(double)));

	// slider2d
	createNavigator();

	// menus & actions
	createMenus();

	// dock panels
	createPanels();

	// status bar
	m_statusLabel = new QLabel();
	parent->statusBar()->addPermanentWidget(m_statusLabel);

	// update actions
	onSceneChanged();
	onSelectionChanged();
	onZoomChanged(1);
	onSceneStatusChanged(m_editorScene->getInfoStatus());

	// search dialog
	m_searchDialog = new CSearchDialog(parent);

	// IO
	m_ioController = new CImportExportUIController(parent);

	// OGDF
#ifdef USE_OGDF
	m_ogdfController = new COGDFLayoutUIController(parent, m_editorScene);
	connect(m_ogdfController, SIGNAL(layoutFinished()), this, SLOT(onLayoutFinished()));
#endif

	// GraphViz
#ifdef USE_GVGRAPH
	m_gvController = new CGVGraphLayoutUIController(parent, m_editorScene);
	connect(m_gvController, SIGNAL(layoutFinished()), this, SLOT(onLayoutFinished()));

#ifdef Q_OS_WIN32
	QString pathToGraphviz = QCoreApplication::applicationDirPath() + "/../tools/graphviz";
	m_optionsData.graphvizPath = QFileInfo(pathToGraphviz).absoluteFilePath();
#else
	m_optionsData.graphvizPath = "";
#endif
	m_gvController->setPathToGraphviz(m_optionsData.graphvizPath);

	m_optionsData.graphvizDefaultEngine = "dot";

	m_ioController->setGVGraphController(m_gvController);
#endif

	// workaround for full screen
#ifndef Q_OS_WIN32
	if (parent->isMaximized())
	{
		parent->showNormal();
		QTimer::singleShot(0, parent, SLOT(showMaximized()));
	}
#endif

	// default scene settings
	readDefaultSceneSettings();

	// backup timer
	connect(&m_backupTimer, &QTimer::timeout, this, &CNodeEditorUIController::doBackup);
}

CNodeEditorUIController::~CNodeEditorUIController()
{
}

// IO

bool CNodeEditorUIController::loadFromFile(const QString &format, const QString &fileName, QString *lastError)
{
	if (m_ioController)
		return m_ioController->loadFromFile(format, fileName, *m_editorScene, lastError);
	else
		return false;
}

bool CNodeEditorUIController::saveToFile(const QString &format, const QString &fileName, QString *lastError)
{
	if (m_ioController)
		return m_ioController->saveToFile(format, fileName, *m_editorScene, lastError);
	else
		return false;
}

// tbd: move to m_ioController
void CNodeEditorUIController::exportFile() { m_ioController->exportImage(*m_editorScene); }

void CNodeEditorUIController::exportPDF() { m_ioController->exportPDF(*m_editorScene); }

void CNodeEditorUIController::exportSVG() { m_ioController->exportSVG(*m_editorScene); }

void CNodeEditorUIController::exportDOT() { m_ioController->exportDOT(*m_editorScene); }

bool CNodeEditorUIController::importCSV(const QString &fileName, QString *lastError)
{
	return m_ioController->importCSV(*m_editorScene, fileName, lastError);
}

// UI

void CNodeEditorUIController::createMenus()
{
	// file actions
	QAction *exportAction = m_parent->getFileExportAction();
	exportAction->setVisible(true);
	exportAction->setText(tr("Export to &Image..."));
	connect(exportAction, &QAction::triggered, this, &CNodeEditorUIController::exportFile);

	QAction *exportActionSVG = new QAction(QIcon(":/Icons/SVG"), tr("Export to &SVG..."));
	m_parent->getFileMenu()->insertAction(exportAction, exportActionSVG);
	connect(exportActionSVG, &QAction::triggered, this, &CNodeEditorUIController::exportSVG);

	QAction *exportActionPDF = new QAction(QIcon(":/Icons/PDF"), tr("Export to &PDF..."));
	m_parent->getFileMenu()->insertAction(exportActionSVG, exportActionPDF);
	connect(exportActionPDF, &QAction::triggered, this, &CNodeEditorUIController::exportPDF);

	QAction *exportActionDOT = new QAction(QIcon(":/Icons/DOT"), tr("Export to &DOT/GraphViz..."));
	m_parent->getFileMenu()->insertAction(exportActionPDF, exportActionDOT);
	connect(exportActionDOT, &QAction::triggered, this, &CNodeEditorUIController::exportDOT);

	m_parent->getFileMenu()->insertSeparator(exportActionDOT);

	// add edit menu
	QMenu *editMenu = new QMenu(QString::fromLocal8Bit("编辑"));
	m_parent->menuBar()->insertMenu(m_parent->getWindowMenuAction(), editMenu);

	QAction *undoAction = editMenu->addAction(QIcon(":/Icons/Undo"), QString::fromLocal8Bit("取消"));
	undoAction->setStatusTip(QString::fromLocal8Bit("撤销最近的编辑"));
	undoAction->setShortcut(QKeySequence::Undo);
	connect(undoAction, &QAction::triggered, this, &CNodeEditorUIController::undo);
	connect(m_editorScene, &CEditorScene::undoAvailable, undoAction, &QAction::setEnabled);
	undoAction->setEnabled(m_editorScene->availableUndoCount());

	QAction *redoAction = editMenu->addAction(QIcon(":/Icons/Redo"), QString::fromLocal8Bit("重做"));
	redoAction->setStatusTip(QString::fromLocal8Bit("重做最近的编辑"));
	redoAction->setShortcut(QKeySequence::Redo);
	connect(redoAction, &QAction::triggered, this, &CNodeEditorUIController::redo);
	connect(m_editorScene, &CEditorScene::redoAvailable, redoAction, &QAction::setEnabled);
	redoAction->setEnabled(m_editorScene->availableRedoCount());

	QAction *selAction = editMenu->addAction(QIcon(":/Icons/SelectAll"), tr("Select All"));
	selAction->setStatusTip(tr("Select all items on the scene"));
	selAction->setToolTip(tr("Select all items"));
	selAction->setShortcut(QKeySequence::SelectAll);
	connect(selAction, &QAction::triggered, m_editorScene, &CEditorScene::selectAll);

	// editMenu->addSeparator();

	findAction = editMenu->addAction(QIcon(":/Icons/Search"), tr("&Find..."));
	findAction->setStatusTip(tr("Search for items and attributes"));
	findAction->setToolTip(tr("Search for items"));
	findAction->setShortcut(QKeySequence::Find);
	findAction->setVisible(false);
	connect(findAction, &QAction::triggered, this, &CNodeEditorUIController::find);

	// edit modes
	editMenu->addSeparator();

	m_editModesGroup = new QActionGroup(this);
	m_editModesGroup->setExclusive(true);
	connect(m_editModesGroup, &QActionGroup::triggered, this, &CNodeEditorUIController::sceneEditMode);

	// scene actions
	editMenu->addSeparator();

	QAction *sceneCropAction = editMenu->addAction(QIcon(":/Icons/Crop"), tr("&Crop Area"));
	sceneCropAction->setStatusTip(tr("Crop document area to contents"));
	connect(sceneCropAction, &QAction::triggered, m_editorScene, &CEditorScene::crop);

	// color schemes
	editMenu->addSeparator();

	m_schemesController = new CColorSchemesUIController(this);
	m_schemesController->setScene(m_editorScene);
	QAction *schemesAction = editMenu->addMenu(m_schemesController->getSchemesMenu());
	schemesAction->setText(QString::fromLocal8Bit("应用颜色"));
	schemesAction->setStatusTip(QString::fromLocal8Bit("将预定义的配色方案应用到文档"));
	// tr("Apply predefined color scheme to the document")

	// scene options
	editMenu->addSeparator();

	QAction *sceneAction = editMenu->addAction(QIcon(":/Icons/Settings"), tr("&Options..."));
	sceneAction->setStatusTip(tr("Change document properties"));
	connect(sceneAction, &QAction::triggered, this, &CNodeEditorUIController::sceneOptions);

	// add edit toolbar
	QToolBar *editToolbar = m_parent->addToolBar(QString::fromLocal8Bit("编辑"));
	editToolbar->setObjectName("editToolbar");
	editToolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

	editToolbar->addAction(undoAction);
	editToolbar->addAction(redoAction);

	editToolbar->addAction(findAction);

	// add edit modes toolbar
	QToolBar *editModesToolbar = m_parent->addToolBar(tr("Edit Modes"));
	editModesToolbar->setObjectName("editModesToolbar");
	editModesToolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

	// add view menu
	m_viewMenu = new QMenu(QString::fromLocal8Bit("查看"));
	m_parent->menuBar()->insertMenu(m_parent->getWindowMenuAction(), m_viewMenu);

	gridAction = m_viewMenu->addAction(QIcon(":/Icons/Grid-Show"), tr("Show &Grid"));
	gridAction->setCheckable(true);
	gridAction->setStatusTip(tr("Show/hide background grid"));
	gridAction->setChecked(m_editorScene->gridEnabled());
	connect(gridAction, SIGNAL(toggled(bool)), m_editorScene, SLOT(enableGrid(bool)));

	gridSnapAction = m_viewMenu->addAction(QIcon(":/Icons/Grid-Snap"), tr("&Snap to Grid"));
	gridSnapAction->setCheckable(true);
	gridSnapAction->setStatusTip(tr("Snap to grid when dragging"));
	gridSnapAction->setChecked(m_editorScene->gridSnapEnabled());
	connect(gridSnapAction, SIGNAL(toggled(bool)), m_editorScene, SLOT(enableGridSnap(bool)));

	m_actionShowNodeIds = m_viewMenu->addAction(tr("Show Node Ids"));
	m_actionShowNodeIds->setCheckable(true);
	m_actionShowNodeIds->setStatusTip(tr("Show/hide node ids"));
	m_actionShowNodeIds->setChecked(m_editorScene->isClassAttributeVisible(class_node, attr_id));
	connect(m_actionShowNodeIds, SIGNAL(toggled(bool)), this, SLOT(showNodeIds(bool)));

	m_actionShowEdgeIds = m_viewMenu->addAction(tr("Show Edge Ids"));
	m_actionShowEdgeIds->setCheckable(true);
	m_actionShowEdgeIds->setStatusTip(tr("Show/hide edge ids"));
	m_actionShowEdgeIds->setChecked(m_editorScene->isClassAttributeVisible(class_edge, attr_id));
	connect(m_actionShowEdgeIds, SIGNAL(toggled(bool)), this, SLOT(showEdgeIds(bool)));

	buildAction = m_viewMenu->addAction(QIcon(":/Icons/Icons/build"), QString::fromLocal8Bit("编译"));
	buildAction->setStatusTip(QString::fromLocal8Bit("编译当前代码"));
	connect(buildAction, &QAction::triggered, this, &CNodeEditorUIController::onClickBuildButton);

	resetZoomAction = m_viewMenu->addAction(QIcon(":/Icons/play"), QString::fromLocal8Bit("开始")); // 开始|暂停 运行 时间间隔为默认值
	connect(resetZoomAction, &QAction::triggered, this, &CNodeEditorUIController::onClickPlayButton);

	fitZoomSelectedAction = m_viewMenu->addAction(QIcon(":/Icons/Icons/step"), QString::fromLocal8Bit("单步调试")); // 向下运行一步
	connect(fitZoomSelectedAction, &QAction::triggered, this, &CNodeEditorUIController::onClickStepForwardButton);

	// add zoom toolbar
	QToolBar *zoomToolbar = m_parent->addToolBar(tr("Zoom"));
	zoomToolbar->setObjectName("zoomToolbar");
	zoomToolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
	zoomToolbar->addAction(buildAction);
	zoomToolbar->addAction(resetZoomAction);
	zoomToolbar->addAction(fitZoomSelectedAction);

	// 添加速度控制滑块
	zoomToolbar->addSeparator();

	// 速度标签
	m_speedLabel = new QLabel(QString::fromLocal8Bit("速度: 500ms"));
	m_speedLabel->setMinimumWidth(80);
	m_speedLabel->setAlignment(Qt::AlignCenter);
	zoomToolbar->addWidget(m_speedLabel);

	// 速度滑块
	m_speedSlider = new QSlider(Qt::Horizontal);
	m_speedSlider->setMinimum(50);	 // 最快50ms
	m_speedSlider->setMaximum(2000); // 最慢2000ms
	m_speedSlider->setValue(500);	 // 默认500ms
	m_speedSlider->setFixedWidth(120);
	m_speedSlider->setToolTip(QString::fromLocal8Bit("调整自动执行速度\n左侧更快，右侧更慢"));

	connect(m_speedSlider, &QSlider::valueChanged, this, &CNodeEditorUIController::onSpeedSliderChanged);

	zoomToolbar->addWidget(m_speedSlider);
}

void CNodeEditorUIController::createPanels()
{
	// 左侧控制面板
	m_parent->createDockWindow(
		"linklistDock", QString::fromLocal8Bit("控制面板"), Qt::LeftDockWidgetArea,
		m_linklistPanel = new LinklistUI(m_parent));
	m_linklistPanel->setScene(m_editorScene);

	// 左下角日志输出面板
	auto *logOutputDock = m_parent->createDockWindow(
		"logOutputDock", QString::fromLocal8Bit("日志输出"), Qt::LeftDockWidgetArea,
		m_logOutputPanel = new QPlainTextEdit(m_parent));

	// 配置日志输出面板
	m_logOutputPanel->setReadOnly(true);		  // 设置为只读
	m_logOutputPanel->setMaximumBlockCount(1000); // 限制最大行数，防止内存占用过多

	// 设置字体
	QFont logFont;
	logFont.setFamily("Consolas"); // 等宽字体
	logFont.setPointSize(10);
	m_logOutputPanel->setFont(logFont);

	// 设置样式
	m_logOutputPanel->setStyleSheet(
		"QPlainTextEdit {"
		"background-color: #ffffff;"
		"color: #2b2b2b;"
		"border: 1px solid #555;"
		"}");

	// 将控制面板和日志面板在左侧垂直排列
	auto *linklistDock = m_parent->findChild<QDockWidget *>("linklistDock");
	if (linklistDock)
	{
		m_parent->splitDockWidget(linklistDock, logOutputDock, Qt::Vertical);
	}

	// 右侧代码追踪面板（默认隐藏）
	auto *quickHelpDock = m_parent->createDockWindow(
		"quickHelpDock", QString::fromLocal8Bit("代码追踪"), Qt::RightDockWidgetArea,
		m_quickHelpPanel = new CQuickHelpUI(m_parent));
	quickHelpDock->setVisible(false);

	// 右侧代码编辑面板
	auto *codeEditorDock = m_parent->createDockWindow(
		"codeEditorDock", QString::fromLocal8Bit("代码编辑器"), Qt::RightDockWidgetArea,
		m_codeEditorPanel = new QTextEdit(m_parent));

	// 配置代码编辑器
	QFont codeFont;
	codeFont.setFamily("JetBrains Mono");
	codeFont.setPointSize(11);
	codeFont.setStyleHint(QFont::TypeWriter);
	m_codeEditorPanel->setFont(codeFont);
	m_codeEditorPanel->setTabStopWidth(60);
	m_codeEditorPanel->setLineWrapMode(QTextEdit::NoWrap);

	// 使用QStringLiteral确保正确的字符编码
	QString defaultCode = loadDefaultCodeFromResource(":/codes/codes/linklist.c");
	if (defaultCode.isEmpty())
	{
		defaultCode = QStringLiteral(
			"#include <stdio.h>\n"
			"\n"
			"int main() {\n"
			"    printf(\"hello world!\\n\");\n"
			"    return 0;\n"
			"}");
	}
	m_codeEditorPanel->setPlainText(defaultCode);
	highlighter = new CHighlighter(m_codeEditorPanel->document());

	// 将代码追踪和代码编辑器设置为标签页模式（在同一区域）
	m_parent->tabifyDockWidget(quickHelpDock, codeEditorDock);

	// 默认显示代码编辑器面板
	codeEditorDock->raise();

	m_linklistPanel->setCQuickHelpUI(m_quickHelpPanel);

	// update view menu with created toolbars & panels
	m_viewMenu->addSeparator();
	QAction *panelsAction = m_viewMenu->addMenu(m_parent->createPopupMenu());
	panelsAction->setText("Toolbars and Panels");

	// update help menu
	QAction *quickHelpAction = quickHelpDock->toggleViewAction();
	quickHelpAction->setShortcut(QKeySequence::HelpContents);
	m_parent->getHelpMenu()->insertAction(
		m_parent->getHelpMenu()->actions().first(),
		quickHelpAction);

	// 为代码编辑器添加菜单项
	QAction *codeEditorAction = codeEditorDock->toggleViewAction();
	m_parent->getHelpMenu()->insertAction(
		quickHelpAction,
		codeEditorAction);

	// 为日志输出面板添加菜单项
	QAction *logOutputAction = logOutputDock->toggleViewAction();
	m_parent->getHelpMenu()->insertAction(
		codeEditorAction,
		logOutputAction);
}

void CNodeEditorUIController::createNavigator()
{
	m_sliderView = new QSint::Slider2d(m_parent);
	m_sliderView->connectSource(m_editorView);

	QToolButton *sliderButton = m_sliderView->makeAsButton();
	m_editorView->setCornerWidget(sliderButton);

	sliderButton->setIcon(QIcon(":/Icons/Navigator"));
	sliderButton->setToolTip(tr("Show scene navigator"));
	connect(m_sliderView, SIGNAL(aboutToShow()), this, SLOT(onNavigatorShown()));

	m_sliderView->setFixedSize(200, 200);
	m_sliderView->setSliderOpacity(0.3);
	m_sliderView->setSliderBrush(Qt::green);
}

void CNodeEditorUIController::onNavigatorShown()
{
	double w = m_editorScene->sceneRect().width();
	double h = m_editorScene->sceneRect().height();
	double cw = w > h ? 200.0 : 200.0 * (w / h);
	double ch = h > w ? 200.0 : 200.0 * (h / w);
	m_sliderView->setFixedSize(cw, ch);

	// Qt bug: update menu size
	QResizeEvent re(m_sliderView->size(), m_sliderView->parentWidget()->size());
	qApp->sendEvent(m_sliderView->parentWidget(), &re);

	QPixmap pm(m_sliderView->size());
	QPainter p(&pm);

	CEditorScene *tempScene = m_editorScene->clone();
	tempScene->enableGrid(false);
	tempScene->enableItemLabels(false);
	tempScene->render(&p);
	delete tempScene;

	m_sliderView->setBackgroundBrush(pm);
}

void CNodeEditorUIController::onSelectionChanged()
{
	// int selectionCount = m_editorScene->selectedItems().size();

	// fitZoomSelectedAction->setEnabled(selectionCount > 0);
}

void CNodeEditorUIController::onSceneChanged()
{
	auto nodes = m_editorScene->getItems<CNode>();
	auto edges = m_editorScene->getItems<CEdge>();

	m_statusLabel->setText(tr("Nodes: %1 | Edges: %2").arg(nodes.size()).arg(edges.size()));

	updateActions();
}

void CNodeEditorUIController::onSceneHint(const QString &text)
{
	m_parent->statusBar()->showMessage(text);
}

void CNodeEditorUIController::onSceneStatusChanged(int status)
{
	bool isAddNodesMode = (m_editorScene->getEditMode() == EM_AddNodes);

	const QString arrowMoveHint = tr(" | Cursor keys - move selected items by one point | Shift + Cursor keys - move selected items by grid step");

	switch (status)
	{
	case SIS_Edit_Label:
		onSceneHint(tr("Enter - finish edit | Esc - cancel edit | Shift + Enter - insert line break"));
		return;

	case SIS_Hover:
		if (isAddNodesMode)
			onSceneHint(tr("Click & drag - create new connection | Double click - edit item's label") + arrowMoveHint);
		else
			onSceneHint(tr("Ctrl + Click - (un)select item | Click & drag or Ctrl/Shift + Cursor keys - move selected items | Ctrl + Click & drag - clone selected items | Double click - edit item's label"));
		return;

	case SIS_Drag:
		onSceneHint(tr("Shift - horizontal or vertical snap | Alt - toggle grid snap"));
		return;

	case SIS_Hover_Port:
		onSceneHint(tr("Click & drag - make a connection at this port | Double click - show port properties"));
		return;

	default:
		if (isAddNodesMode)
			onSceneHint(tr("Click - create new node | Click & drag - create new connection") + arrowMoveHint);
		else
			onSceneHint(tr("Click & drag - select an area") + arrowMoveHint);
	}
}

void CNodeEditorUIController::onSceneDoubleClicked(QGraphicsSceneMouseEvent * /*mouseEvent*/, QGraphicsItem *clickedItem)
{
	CNodePort *port = dynamic_cast<CNodePort *>(clickedItem);
	if (port)
		editNodePort(*port);
}

void CNodeEditorUIController::sceneEditMode(QAction *act)
{
	int mode = act->data().toInt();
	m_editorScene->setEditMode((EditMode)mode);
}

void CNodeEditorUIController::onEditModeChanged(int mode)
{
	modeNodesAction->setChecked(mode == EM_AddNodes);
	modeDefaultAction->setChecked(mode == EM_Default);
	modeTransformAction->setChecked(mode == EM_Transform);
	modeFactorAction->setChecked(mode == EM_Factor);
}

void CNodeEditorUIController::doBackup()
{
	QString backupFileName = m_parent->getCurrentFileName();
	if (backupFileName.isEmpty())
	{
		m_parent->statusBar()->showMessage(tr("Cannot backup non-saved document"), 2000);
		return;
	}
	else
	{
		backupFileName = CUtils::cutLastSuffix(backupFileName) + ".bak.xgr";
	}

	m_parent->statusBar()->showMessage(tr("Running backup... (%1)").arg(backupFileName));
	qApp->processEvents();

	CFileSerializerXGR writer;
	if (writer.save(backupFileName, *m_editorScene))
	{
		m_parent->statusBar()->showMessage(tr("Backup done (%1)").arg(backupFileName), 2000);
	}
	else
	{
		m_parent->statusBar()->showMessage(tr("Backup failed (%1)").arg(backupFileName), 2000);
	}
}

void CNodeEditorUIController::onNewDocumentCreated()
{
	readDefaultSceneSettings();

	m_editorScene->createClassAttribute("", QString::fromLocal8Bit("注解").toLatin1(), "Comment", QString(), ATTR_NONE);
	m_editorScene->createClassAttribute("", "creator", "Creator of document",
										QApplication::applicationName() + " " + QApplication::applicationVersion(), ATTR_NONE);

	// store newly created state
	m_editorScene->addUndoState();
}

void CNodeEditorUIController::onDocumentLoaded(const QString &fileName)
{
	QSettings &settings = m_parent->getApplicationSettings();

	// read custom topology of the current document
	settings.beginGroup("CustomFiles");

	QString filename = QFileInfo(fileName).fileName();
	if (!filename.isEmpty() && settings.childGroups().contains(filename))
	{
		settings.beginGroup(filename);

		settings.beginGroup("UI/Topology");
		m_connectionsPanel->doReadSettings(settings);
		settings.endGroup();

		settings.endGroup();
	}

	settings.endGroup();

	// workaround: always make the labels visible
	m_editorScene->setClassAttributeVisible(class_item, attr_label, true);
	m_editorScene->setClassAttributeVisible(class_node, attr_label, true);
	m_editorScene->setClassAttributeVisible(class_edge, attr_label, true);

	// store newly created state
	m_editorScene->setInitialState();

	// center scene contents
	m_editorView->centerContent();
}

QSettings &CNodeEditorUIController::getApplicationSettings() const
{
	return m_parent->getApplicationSettings();
}

void CNodeEditorUIController::doReadSettings(QSettings &settings)
{
	// options
	int cacheRam = QPixmapCache::cacheLimit();
	cacheRam = settings.value("cacheRam", cacheRam).toInt();
	QPixmapCache::setCacheLimit(cacheRam);

	bool isAA = m_editorView->renderHints().testFlag(QPainter::Antialiasing);
	isAA = settings.value("antialiasing", isAA).toBool();
	m_editorView->setRenderHint(QPainter::Antialiasing, isAA);
	m_editorScene->setFontAntialiased(isAA);

	m_optionsData.backupPeriod = settings.value("backupPeriod", m_optionsData.backupPeriod).toInt();

	settings.beginGroup("GraphViz");
	m_optionsData.graphvizPath = settings.value("path", m_optionsData.graphvizPath).toString();
	m_optionsData.graphvizDefaultEngine = settings.value("defaultEngine", m_optionsData.graphvizDefaultEngine).toString();
	settings.endGroup();

	updateSceneOptions();

	// IO
	settings.beginGroup("IO");
	m_ioController->doReadSettings(settings);
	settings.endGroup();

	// UI elements
	settings.beginGroup("UI/ItemProperties");
	// m_propertiesPanel->doReadSettings(settings);
	settings.endGroup();

	settings.beginGroup("UI/ClassAttributes");
	// m_defaultsPanel->doReadSettings(settings);
	settings.endGroup();
}

void CNodeEditorUIController::doWriteSettings(QSettings &settings)
{
	// temp
	writeDefaultSceneSettings();

	bool isAA = m_editorView->renderHints().testFlag(QPainter::Antialiasing);
	settings.setValue("antialiasing", isAA);

	int cacheRam = QPixmapCache::cacheLimit();
	settings.setValue("cacheRam", cacheRam);

	settings.setValue("backupPeriod", m_optionsData.backupPeriod);

	// Graphviz
	settings.beginGroup("GraphViz");
	settings.setValue("path", m_optionsData.graphvizPath);
	settings.setValue("defaultEngine", m_optionsData.graphvizDefaultEngine);
	settings.endGroup();

	// IO
	settings.beginGroup("IO");
	m_ioController->doWriteSettings(settings);
	settings.endGroup();

	// UI elements
	settings.beginGroup("UI/ItemProperties");
	// m_propertiesPanel->doWriteSettings(settings);
	settings.endGroup();

	settings.beginGroup("UI/ClassAttributes");
	// m_defaultsPanel->doWriteSettings(settings);
	settings.endGroup();

	// custom topology of the current document
	settings.beginGroup("CustomFiles");

	QString filename = QFileInfo(m_parent->getCurrentFileName()).fileName();
	if (!filename.isEmpty())
	{
		settings.beginGroup(filename);

		settings.beginGroup("UI/Topology");
		m_connectionsPanel->doWriteSettings(settings);
		settings.endGroup();

		settings.endGroup();
	}

	settings.endGroup();
}

void CNodeEditorUIController::readDefaultSceneSettings()
{
	QSettings &settings = m_parent->getApplicationSettings();

	settings.beginGroup("Scene/Defaults");

	bool showNodeIds = settings.value("showNodeIds", true).toBool();
	bool showEdgeIds = settings.value("showEdgeIds", true).toBool();

	QColor bgColor = settings.value("background", m_editorScene->backgroundBrush().color()).value<QColor>();
	QPen gridPen = settings.value("grid.color", m_editorScene->getGridPen()).value<QPen>();
	int gridSize = settings.value("grid.size", m_editorScene->getGridSize()).toInt();
	bool gridEnabled = settings.value("grid.enabled", m_editorScene->gridEnabled()).toBool();
	bool gridSnap = settings.value("grid.snap", m_editorScene->gridSnapEnabled()).toBool();

	settings.endGroup();

	// workaround: always make the labels visible
	m_editorScene->setClassAttributeVisible(class_item, attr_label, true);
	m_editorScene->setClassAttributeVisible(class_node, attr_label, true);
	m_editorScene->setClassAttributeVisible(class_edge, attr_label, true);

	m_editorScene->setClassAttributeVisible(class_node, attr_id, showNodeIds);
	m_editorScene->setClassAttributeVisible(class_edge, attr_id, showEdgeIds);
	m_editorScene->setBackgroundBrush(bgColor);
	m_editorScene->setGridPen(gridPen);
	m_editorScene->setGridSize(gridSize);
	m_editorScene->enableGrid(gridEnabled);
	m_editorScene->enableGridSnap(gridSnap);

	updateFromActions();
}

void CNodeEditorUIController::writeDefaultSceneSettings()
{
	QSettings &settings = m_parent->getApplicationSettings();

	settings.beginGroup("Scene/Defaults");

	bool showNodeIds = m_editorScene->isClassAttributeVisible(class_node, attr_id);
	bool showEdgeIds = m_editorScene->isClassAttributeVisible(class_edge, attr_id);
	// bool showLabels = m_editorScene->isClassAttributeVisible("item", "label");

	settings.setValue("showNodeIds", showNodeIds);
	settings.setValue("showEdgeIds", showEdgeIds);

	settings.setValue("background", m_editorScene->backgroundBrush().color());
	settings.setValue("grid.color", m_editorScene->getGridPen());
	settings.setValue("grid.size", m_editorScene->getGridSize());
	settings.setValue("grid.enabled", m_editorScene->gridEnabled());
	settings.setValue("grid.snap", m_editorScene->gridSnapEnabled());

	settings.endGroup();

	settings.sync();
}

void CNodeEditorUIController::sceneOptions()
{
	CSceneOptionsDialog dialog;

#ifdef USE_GVGRAPH
	connect(&dialog, &CSceneOptionsDialog::testGraphviz, m_gvController, &CGVGraphLayoutUIController::runGraphvizTest);
#endif

	if (dialog.exec(*m_editorScene, *m_editorView, m_optionsData))
	{
		updateSceneOptions();

		m_parent->writeSettings();
	}
}

void CNodeEditorUIController::updateSceneOptions()
{
#ifdef USE_GVGRAPH
	if (m_gvController)
	{
		m_gvController->setPathToGraphviz(m_optionsData.graphvizPath);
		m_gvController->setDefaultEngine(m_optionsData.graphvizDefaultEngine);
	}
#endif

	if (m_optionsData.backupPeriod > 0)
	{
		m_backupTimer.setInterval(m_optionsData.backupPeriod * 60000);
		m_backupTimer.start();
	}
	else
		m_backupTimer.stop();

	updateActions();
}

void CNodeEditorUIController::updateActions()
{
	if (m_editorScene)
	{
		gridAction->setChecked(m_editorScene->gridEnabled());
		gridSnapAction->setChecked(m_editorScene->gridSnapEnabled());

		m_actionShowNodeIds->setChecked(m_editorScene->isClassAttributeVisible(class_node, attr_id));
		m_actionShowEdgeIds->setChecked(m_editorScene->isClassAttributeVisible(class_edge, attr_id));
	}
}

void CNodeEditorUIController::updateFromActions()
{
	if (m_editorScene)
	{
		m_editorScene->setClassAttributeVisible(class_node, attr_id, m_actionShowNodeIds->isChecked());
		m_editorScene->setClassAttributeVisible(class_edge, attr_id, m_actionShowEdgeIds->isChecked());
	}
}

void CNodeEditorUIController::onLayoutFinished()
{
	m_editorScene->crop();

	// make an option??
	// m_editorView->fitToView();
}

// zooming

void CNodeEditorUIController::onZoomChanged(double currentZoom)
{
	// resetZoomAction2->setText(QString("%1%").arg((int)(currentZoom * 100)));

	// fitZoomBackAction->setEnabled(m_editorView->getZoomBeforeFit() > 0);
}

void CNodeEditorUIController::zoom()
{
	m_editorView->zoomBy(1.3);
}

void CNodeEditorUIController::unzoom()
{
	m_editorView->zoomBy(1.0 / 1.3);
}

void CNodeEditorUIController::resetZoom()
{
	m_editorView->zoomTo(1.0);
}

// other actions

void CNodeEditorUIController::factorNodes()
{
	CNodesFactorDialog dialog;
	if (dialog.exec(*m_editorScene) == QDialog::Accepted)
		m_editorScene->addUndoState();
	else
		m_editorScene->revertUndoState();
}

void CNodeEditorUIController::addNodePort()
{
	CNode *node = dynamic_cast<CNode *>(m_editorScene->getContextMenuTrigger());
	if (!node)
		return;

	CNodePort *port = node->addPort();
	if (!port)
		return;

	CNodePortEditorDialog dialog;
	if (dialog.exec(*port) == QDialog::Accepted)
		m_editorScene->addUndoState();
	else
		delete port;
}

void CNodeEditorUIController::editNodePort()
{
	CNodePort *port = dynamic_cast<CNodePort *>(m_editorScene->getContextMenuTrigger());
	if (port)
		editNodePort(*port);
}

void CNodeEditorUIController::editNodePort(CNodePort &port)
{
	CNodePortEditorDialog dialog;
	if (dialog.exec(port) == QDialog::Accepted)
		m_editorScene->addUndoState();
	else
		m_editorScene->revertUndoState();
}

void CNodeEditorUIController::find()
{
	m_searchDialog->exec(*m_editorScene);
}

void CNodeEditorUIController::showNodeIds(bool on)
{
	m_editorScene->setClassAttributeVisible(class_node, attr_id, on);

	m_editorScene->addUndoState();
}

void CNodeEditorUIController::showEdgeIds(bool on)
{
	m_editorScene->setClassAttributeVisible(class_edge, attr_id, on);

	m_editorScene->addUndoState();
}

void CNodeEditorUIController::undo()
{
	m_editorScene->undo();

	updateFromActions();
}

void CNodeEditorUIController::redo()
{
	m_editorScene->redo();

	updateFromActions();
}

void CNodeEditorUIController::changeItemId()
{
	auto sceneActions = dynamic_cast<CNodeSceneActions *>(m_editorScene->getActions());
	int nodesCount = m_editorScene->getSelectedNodes().size();
	int edgesCount = m_editorScene->getSelectedEdges().size();

	if (nodesCount == 1 && edgesCount == 0 && sceneActions)
	{
		sceneActions->editNodeId(m_editorScene->getSelectedNodes().first());
		return;
	}

	if (nodesCount == 0 && edgesCount == 1 && sceneActions)
	{
		sceneActions->editEdgeId(m_editorScene->getSelectedEdges().first());
		return;
	}
}

QString CNodeEditorUIController::loadDefaultCodeFromResource(const QString &resourcePath)
{
	if (!QFile::exists(resourcePath))
	{
		m_logOutputPanel->appendPlainText(QString(" no exist %1").arg(resourcePath));
	}
	QFile file(resourcePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		if (m_logOutputPanel)
		{
			m_logOutputPanel->appendPlainText(QString(" can not open %1").arg(resourcePath));
		}
	}

	QTextStream in(&file);
	in.setCodec("UTF-8");
	QString content = in.readAll();
	file.close();

	return content;
}

void CNodeEditorUIController::highlightLine(int lineNum)
{
	if (lineNum < 0)
		return;

	QTextDocument *doc = m_codeEditorPanel->document();
	QTextBlock block = doc->findBlockByNumber(lineNum - 1);
	if (!block.isValid())
		return;

	QTextCursor cursor(block);
	cursor.select(QTextCursor::LineUnderCursor);

	// 清除之前的高亮
	m_codeEditorPanel->setExtraSelections(QList<QTextEdit::ExtraSelection>());

	// 设置当前行的高亮
	QList<QTextEdit::ExtraSelection> extraSelections;
	QTextEdit::ExtraSelection selection;
	QColor highlightColor(255, 255, 0, 75);
	selection.format.setBackground(highlightColor);
	selection.format.setProperty(QTextFormat::FullWidthSelection, true);
	selection.cursor = cursor;
	extraSelections.append(selection);

	m_codeEditorPanel->setExtraSelections(extraSelections);

	QTextCursor tempCursor(block);
	m_codeEditorPanel->setTextCursor(tempCursor); // 临时定位
	m_codeEditorPanel->ensureCursorVisible();
}

void CNodeEditorUIController::doVisualWork(QString output)
{
	QRegularExpression insertHeadRegex(R"(INSERT_HEAD (\d+))");
	QRegularExpression insertTailRegex(R"(INSERT_TAIL (\d+))");
	QRegularExpression deleteRegex(R"(DELETE (\d+))");

	QRegularExpressionMatch match;

	if ((match = insertHeadRegex.match(output)).hasMatch())
	{
		QString value = match.captured(1);
		m_logOutputPanel->appendPlainText(match.captured(0));
		m_linklistPanel->headinsert(value);
	}
	else if ((match = insertTailRegex.match(output)).hasMatch())
	{
		QString value = match.captured(1);
		m_logOutputPanel->appendPlainText(match.captured(0));
		m_linklistPanel->tailinsert(value);
	}
	else if ((match = deleteRegex.match(output)).hasMatch())
	{
		QString value = match.captured(1);
		m_logOutputPanel->appendPlainText(match.captured(0));
		m_linklistPanel->deletenode(value);
	}
}

void CNodeEditorUIController::startGDBProcess()
{
	// 初始化gdb进程
	gdbProcess = new QProcess(this);
	gdbProcess->setProcessChannelMode(QProcess::MergedChannels);

	// 启动定时器，实现自动运行功能
	autoStepTimer = new QTimer(this);
	connect(autoStepTimer, &QTimer::timeout, [=]()
			{
		if (fitZoomSelectedAction->isEnabled()) {
			fitZoomSelectedAction->triggered();  // 自动触发单步执行
		} });

	connect(gdbProcess, &QProcess::readyReadStandardOutput, [=]()
			{
		QString output = gdbProcess->readAllStandardOutput();

		doVisualWork(output);

		// 匹配“at路径”格式（代码行高亮）
		QRegularExpression regexWithPath(R"(at [^\n]*[\\/]temp_code\.c:(\d+))");
		QRegularExpressionMatch matchWithPath = regexWithPath.match(output);
		int lineNumber = -1;
		if (matchWithPath.hasMatch()) {
			lineNumber = matchWithPath.captured(1).toInt();
		}
		else {
			// 匹配“直接行号”格式
			QRegularExpression regexLineOnly(R"(^(\d+)\s+.+)");  // 行首是数字后面跟空格
			QRegularExpressionMatch matchLineOnly = regexLineOnly.match(output);
			if (matchLineOnly.hasMatch()) {
				lineNumber = matchLineOnly.captured(1).toInt();
			}
		}
		if (lineNumber != -1) {
			highlightLine(lineNumber); // 调用高亮函数
		}

		// 程序结束检测
		if (output.contains("exited normally") || output.contains("exited with code")) {
			m_logOutputPanel->appendPlainText(" Program execution completed!");
			playButtonFlag = 1;
			resetZoomAction->setText(QString::fromLocal8Bit("开始"));
			resetZoomAction->setIcon(QIcon(":/Icons/play"));

			gdbProcess->write("quit\n");
			autoStepTimer->stop();  // 停止计时

		} });
}

// 编译程序
void CNodeEditorUIController::onClickBuildButton()
{
	// 获取代码内容
	QString code = m_codeEditorPanel->toPlainText();
	if (code.trimmed().isEmpty())
	{
		m_logOutputPanel->appendPlainText(" The code is empty and cannot be compiled!");
		return;
	}

	// 保存代码到临时文件 `temp_code.c`
	QString filePath = QDir::currentPath() + "/temp_code.c";
	QFile file(filePath);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		m_logOutputPanel->appendPlainText(" Unable to save code file!");
		return;
	}
	QTextStream out(&file);
	out << code;
	file.close();

	// 生成输出文件 `temp_code.exe`
	QString outputFile = "temp_code.exe";
	QString compileCommand = QString("gcc \"%1\" -o \"%2\" -g -Wall -Wextra -std=c99").arg(filePath, outputFile);

	// 创建编译进程
	compilerProcess = new QProcess(this);
	compilerProcess->setProcessChannelMode(QProcess::MergedChannels);

	connect(compilerProcess, &QProcess::readyRead, [=]()
			{ m_logOutputPanel->appendPlainText(compilerProcess->readAll()); });

	connect(compilerProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
			[=](int exitCode, QProcess::ExitStatus status)
			{
				if (status == QProcess::NormalExit && exitCode == 0)
				{
					m_logOutputPanel->appendPlainText(" Compilation successful!");
				}
				else
				{
					m_logOutputPanel->appendPlainText(" Compilation failed, please check for errors!");
				}
				compilerProcess->deleteLater();
			});

	// 执行编译命令
	compilerProcess->start(compileCommand);
}
// 走到起点
void CNodeEditorUIController::onClickGoToBeginButton()
{
	m_linklistPanel->goToBeginButton();
}
// 后退一步
void CNodeEditorUIController::onClickStepBackButton()
{
	m_linklistPanel->stepBackButton();
}
// 运行按钮
void CNodeEditorUIController::onClickPlayButton()
{
	if (playButtonFlag == 1) // 开始运行
	{
		playButtonFlag = 0;
		resetZoomAction->setText(QString::fromLocal8Bit("暂停"));
		resetZoomAction->setIcon(QIcon(":/Icons/suspend"));

		// 启动 GDB 或继续执行
		if (gdbProcess->state() != QProcess::Running)
		{
			gdbProcess->start("gdb temp_code.exe");
			if (!gdbProcess->waitForStarted(1000))
			{
				m_logOutputPanel->appendPlainText("CAN NOT ACTIVE GDB！");
				playButtonFlag = 1;
				resetZoomAction->setText(QString::fromLocal8Bit("开始"));
				resetZoomAction->setIcon(QIcon(":/Icons/play"));
				buildAction->setEnabled(true);
				fitZoomSelectedAction->setEnabled(true);
				return;
			}
			gdbProcess->write("start\n");
		}

		// 使用当前滑块设置的间隔启动定时器
		autoStepTimer->start(m_stepInterval);
	}
	else if (playButtonFlag == 0) // 暂停状态
	{
		playButtonFlag = 1;
		resetZoomAction->setText(QString::fromLocal8Bit("开始"));
		resetZoomAction->setIcon(QIcon(":/Icons/play"));
		buildAction->setEnabled(true);
		fitZoomSelectedAction->setEnabled(true);

		if (gdbProcess && gdbProcess->state() == QProcess::Running)
		{
			gdbProcess->write("interrupt\n");
		}
		autoStepTimer->stop();
	}
}
// 前进一步
void CNodeEditorUIController::onClickStepForwardButton()
{
	if (gdbProcess && gdbProcess->state() == QProcess::Running)
		gdbProcess->write("step\n");
}
// 走到终点
void CNodeEditorUIController::onClickGoToEndButton() // 走到终点
{
	m_linklistPanel->goToEndButton();
}

void CNodeEditorUIController::onSpeedSliderChanged(int value)
{
	m_stepInterval = value;
	updateSpeedDisplay(value);

	// 如果定时器正在运行，更新间隔
	if (autoStepTimer && autoStepTimer->isActive())
	{
		autoStepTimer->start(m_stepInterval);
	}
}

void CNodeEditorUIController::updateSpeedDisplay(int intervalMs)
{
	if (m_speedLabel)
	{
		QString displayText;
		if (intervalMs <= 100)
		{
			displayText = QString::fromLocal8Bit("速度: 极快");
		}
		else if (intervalMs <= 300)
		{
			displayText = QString::fromLocal8Bit("速度: 快");
		}
		else if (intervalMs <= 700)
		{
			displayText = QString::fromLocal8Bit("速度: 正常");
		}
		else if (intervalMs <= 1200)
		{
			displayText = QString::fromLocal8Bit("速度: 慢");
		}
		else
		{
			displayText = QString::fromLocal8Bit("速度: 极慢");
		}

		m_speedLabel->setText(displayText);
		m_speedLabel->setToolTip(QString("%1ms").arg(intervalMs));
	}
}