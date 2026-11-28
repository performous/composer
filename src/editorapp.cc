#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QMessageBox>
#include <QFileDialog>
#include <QDesktopServices>
#include <QClipboard>
#include <QMimeData>
#include <QWhatsThis>
#include <QUrl>
#include <QCloseEvent>
#include <QPainter>
#include <QSettings>
#include <QSaveFile>
#include <QToolBar>
#include <QToolButton>
#include <QFontDatabase>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLabel>
#include <algorithm>
#include <cmath>
#include <QTimer>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QMediaMetaData>
#include <iostream>
#include "config.hh"
#include "editorapp.hh"
#include "notelabel.hh"
#include "songparser.hh"
#include "songwriter.hh"
#include "textcodecselector.hh"
#include "gettingstarted.hh"
#include "busydialog.hh"
#include "util.hh"
#include "theme.hh"
#include <QScrollArea>
#include <QSet>

namespace {
	static const QString PROJECT_SAVE_FILE_EXTENSION = "songproject"; // FIXME: Nice extension here
	static const quint32 PROJECT_SAVE_FILE_MAGIC = 0x50455350;
	static const quint32 PROJECT_SAVE_FILE_VERSION = 101; // File format version 1.01
	static const QDataStream::Version PROJECT_SAVE_FILE_STREAM_VERSION = QDataStream::Qt_4_7;

	// Helper function scans widget's children and sets their status tips to their tooltips
	void handleTips(QWidget *widget) {
		QObjectList objs = widget->children();
		objs.push_back(widget); // Handle the parent too
		for (int i = 0; i < objs.size(); ++i) {
			QWidget *child = qobject_cast<QWidget*>(objs[i]);
			if (!child) continue;
			if (!child->toolTip().isEmpty() && child->statusTip().isEmpty())
				child->setStatusTip(child->toolTip());
		}
	}
}

EditorApp::EditorApp(QWidget *parent)
	: QMainWindow(parent), gettingStarted(), noteGraph(), player(), synth(), statusbarProgress(),
	projectFileName(), latestPath(QDir::homePath()), currentBufferPlayer()
{
	ui.setupUi(this);
	readSettings();

	ui.helpDock->setVisible(false);

	// View > Dark theme
	{
		QAction* darkTheme = new QAction(tr("&Dark theme"), this);
		darkTheme->setCheckable(true);
		darkTheme->setChecked(QSettings().value("darktheme", true).toBool());
		darkTheme->setStatusTip(tr("Switch between the dark theme and the system look"));
		ui.menu_View->addSeparator();
		ui.menu_View->addAction(darkTheme);
		connect(darkTheme, &QAction::toggled, this, [](bool dark) {
			QSettings().setValue("darktheme", dark);
			Theme::apply(*qApp, dark);
		});
	}

	// Some icons to make menus etc prettier
	setWindowIcon(QIcon::fromTheme("composer", QIcon(":/icons/composer.png")));
	ui.actionNew->setIcon(QIcon::fromTheme("document-new", QIcon(":/icons/document-new.png")));
	ui.actionOpen->setIcon(QIcon::fromTheme("document-open", QIcon(":/icons/document-open.png")));
	ui.actionSave->setIcon(QIcon::fromTheme("document-save", QIcon(":/icons/document-save.png")));
	ui.actionSaveAs->setIcon(QIcon::fromTheme("document-save-as", QIcon(":/icons/document-save-as.png")));
	ui.actionExit->setIcon(QIcon::fromTheme("application-exit", QIcon(":/icons/application-exit.png")));
	ui.actionUndo->setIcon(QIcon::fromTheme("edit-undo", QIcon(":/icons/edit-undo.png")));
	ui.actionRedo->setIcon(QIcon::fromTheme("edit-redo", QIcon(":/icons/edit-redo.png")));
	ui.actionCut->setIcon(QIcon::fromTheme("edit-cut", QIcon(":/icons/edit-cut.png")));
	ui.actionCopy->setIcon(QIcon::fromTheme("edit-copy", QIcon(":/icons/edit-copy.png")));
	ui.actionPaste->setIcon(QIcon::fromTheme("edit-paste", QIcon(":/icons/edit-paste.png")));
	ui.actionDelete->setIcon(QIcon::fromTheme("edit-delete", QIcon(":/icons/edit-delete.png")));
	ui.actionSelectAll->setIcon(QIcon::fromTheme("edit-select-all", QIcon(":/icons/edit-select-all.png")));
	ui.actionSelectAllAfter->setIcon(QIcon::fromTheme("edit-select-all", QIcon(":/icons/edit-select-all.png")));
	ui.menuPreferences->setIcon(QIcon::fromTheme("preferences-other", QIcon(":/icons/preferences-other.png")));
	ui.actionMusicFile->setIcon(QIcon::fromTheme("insert-object", QIcon(":/icons/insert-object.png")));
	ui.actionAdditionalMusicFile->setIcon(QIcon::fromTheme("insert-object", QIcon(":/icons/insert-object.png")));
	ui.actionLyricsFromFile->setIcon(QIcon::fromTheme("insert-text", QIcon(":/icons/insert-text.png")));
	ui.actionLyricsFromClipboard->setIcon(QIcon::fromTheme("insert-text", QIcon(":/icons/insert-text.png")));
	ui.actionLyricsFromLRCFile->setIcon(QIcon::fromTheme("insert-text", QIcon(":/icons/insert-text.png")));
	ui.actionZoomIn->setIcon(QIcon::fromTheme("zoom-in", QIcon(":/icons/zoom-in.png")));
	ui.actionZoomOut->setIcon(QIcon::fromTheme("zoom-out", QIcon(":/icons/zoom-out.png")));
	ui.actionResetZoom->setIcon(QIcon::fromTheme("zoom-original", QIcon(":/icons/zoom-original.png")));
	ui.actionHelp->setIcon(QIcon::fromTheme("help-contents", QIcon(":/icons/help-contents.png")));
	ui.actionWhatsThis->setIcon(QIcon::fromTheme("help-hint", QIcon(":/icons/help-hint.png")));
	ui.actionAbout->setIcon(QIcon::fromTheme("help-about", QIcon(":/icons/help-about.png")));
	ui.cmdPlay->setIcon(QIcon::fromTheme("media-playback-start", QIcon(":/icons/media-playback-start.png")));

	m_scrollBar = new ScrollBar([this](QPainter& painter, QRect const& area) {
			// Song overview: phrase starts as faint lines, notes as small bars at their pitch
			if (!noteGraph) return;
			const double endTime = noteGraph->getSongLengthInSeconds();
			if (endTime < 1.0) return;
			const double w = area.width(), h = area.height();
			auto px = [&](double t) { return area.left() + t * w / endTime; };
			auto py = [&](int note) { return area.top() + h - (clamp(note, 0, NoteGraphWidget::NoteCount - 1) + 0.5) * h / double(NoteGraphWidget::NoteCount); };
			const QColor phraseColor(255, 255, 255, 40);
			const QColor noteColor(0xf0, 0xb2, 0x3c);
			const QColor goldenColor(0xff, 0xe0, 0x66);
			const QColor freestyleColor(0x3f, 0xb9, 0x50);
			for (const NoteLabel* nl: noteGraph->noteLabels()) {
				const Note& n = nl->note();
				const double x1 = px(n.begin), x2 = std::max(px(n.end), x1 + 1.5);
				if (n.lineBreak) {
					painter.setPen(QPen(phraseColor, 1));
					painter.drawLine(QPointF(x1, area.top()), QPointF(x1, area.bottom()));
				}
				const QColor& c = n.type == Note::GOLDEN ? goldenColor : n.type == Note::FREESTYLE ? freestyleColor : noteColor;
				painter.fillRect(QRectF(x1, py(n.note) - 1.5, x2 - x1, 3), c);
			}
		}, Qt::Orientation::Horizontal);
	
	ui.noteGraphScroller->setHorizontalScrollBar(m_scrollBar);
	
	setupToolBar();
	setupRecentFiles();
	setAcceptDrops(true);
	ui.actionRedo->setShortcuts({ QKeySequence("Ctrl+Shift+Z"), QKeySequence("Ctrl+Y") });
	ui.actionSaveAs->setShortcut(QKeySequence::SaveAs);

	// Give the note graph the space, the controls below only what they need
	ui.tabWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	ui.verticalSpacer->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Minimum);
	ui.verticalSpacer_2->changeSize(0, 0, QSizePolicy::Minimum, QSizePolicy::Minimum);
	if (QBoxLayout* vl = qobject_cast<QBoxLayout*>(ui.centralwidget->layout())) vl->setStretchFactor(ui.topFrame, 1);

	// Statusbar stuff
	statusbarButton = new QPushButton(NULL);
	ui.statusbar->addPermanentWidget(statusbarButton);
	statusbarButton->setText(tr("&Abort"));
	statusbarButton->hide();
	statusbarProgress = new QProgressBar(NULL);
	ui.statusbar->addPermanentWidget(statusbarProgress);
	statusbarProgress->hide();

	setWindowModified(false);
	updateMenuStates();

	// Audio stuff
	player = new QMediaPlayer(this);
	audioOutput = new QAudioOutput(this);
	player->setAudioOutput(audioOutput);
	bufferPlayers[0] = new BufferPlayer(this);
	bufferPlayers[1] = new BufferPlayer(this);

	// Audio signals
	connect(player, &QMediaPlayer::positionChanged, this, &EditorApp::audioTick);
	connect(player, &QMediaPlayer::playbackStateChanged, this, &EditorApp::playerStateChanged);
	connect(player, &QMediaPlayer::errorOccurred, this, &EditorApp::playerError);
	connect(player, &QMediaPlayer::metaDataChanged, this, &EditorApp::metaDataChanged);
	connect(player, &QMediaPlayer::playbackRateChanged, this, &EditorApp::playbackRateChanged);
	connect(player, &QMediaPlayer::durationChanged, this, [this] { updateTimeLabel(player->position()); });

	// The piano keys
	piano = new Piano(ui.topFrame);
	QHBoxLayout *hl = new QHBoxLayout(ui.topFrame);
	hl->setContentsMargins(0, 0, 0, 0);
	hl->setSpacing(0);
	hl->addWidget(piano);
	hl->addWidget(ui.noteGraphScroller);
	ui.topFrame->setLayout(hl);
	connect(ui.noteGraphScroller->verticalScrollBar(), &QScrollBar::valueChanged, this, &EditorApp::updatePiano);

	// NoteGraph setup down here so that the objects we setup signals are already created
	setupNoteGraph();
	updateNoteInfo(NULL);

	connect(ui.cmdMusicFile, &QPushButton::clicked, this, &EditorApp::on_actionMusicFile_triggered);
	connect(ui.cmdVideoFile, &QPushButton::clicked, this, &EditorApp::chooseVideoFile);

	song.reset(new Song);

	// Set status tips to tool tips
	handleTips(ui.tabGeneral);
	handleTips(ui.tabSong);

	QSettings settings;
	if (settings.value("showhelp", true).toBool())
		on_actionGettingStarted_triggered();
}

void EditorApp::setupNoteGraph()
{
	noteGraph = new NoteGraphWidget(NULL);
	ui.noteGraphScroller->setWidget(noteGraph); // Deletes previous widget

	// Splitter sizes cannot be set through designer :(
	//QList<int> ss; ss.push_back(700); ss.push_back(300); // Proportions, not pixels
	//ui.splitter->setSizes(ss);

	// Signals/slots
	connect(noteGraph, SIGNAL(operationDone(const Operation&)), this, SLOT(operationDone(const Operation&)));
	connect(noteGraph, SIGNAL(updateNoteInfo(NoteLabel*)), this, SLOT(updateNoteInfo(NoteLabel*)));
	connect(noteGraph, SIGNAL(statusBarMessage(QString)), this, SLOT(statusBarMessage(QString)));
	connect(noteGraph, SIGNAL(updatedNotes()), this, SLOT(updatedNotes()));
	connect(statusbarButton, SIGNAL(clicked()), noteGraph, SLOT(abortPitch()));
	connect(ui.noteGraphScroller->horizontalScrollBar(), SIGNAL(valueChanged(int)), noteGraph, SLOT(updatePitch()));
	connect(ui.noteGraphScroller->verticalScrollBar(), SIGNAL(valueChanged(int)), noteGraph, SLOT(updatePitch()));
	// The ruler and note names are sticky in the viewport: repaint them on scroll
	connect(ui.noteGraphScroller->horizontalScrollBar(), &QScrollBar::valueChanged, noteGraph, qOverload<>(&QWidget::update));
	connect(ui.noteGraphScroller->verticalScrollBar(), &QScrollBar::valueChanged, noteGraph, qOverload<>(&QWidget::update));
	if (piano) piano->setNoteGraph(noteGraph, ui.noteGraphScroller);
	connect(ui.actionCut, SIGNAL(triggered()), noteGraph, SLOT(cut()));
	connect(ui.actionCopy, SIGNAL(triggered()), noteGraph, SLOT(copy()));
	connect(ui.actionPaste, SIGNAL(triggered()), noteGraph, SLOT(paste()));
	connect(ui.cmdTimeSentence, SIGNAL(pressed()), noteGraph, SLOT(timeSentence()));
	connect(ui.cmdTimeNote,SIGNAL(pressed()),noteGraph, SLOT(timeSyllable()));
	connect(ui.cmdSkipSentence, SIGNAL(pressed()), noteGraph, SLOT(selectNextSentenceStart()));
	connect(ui.chkGrabSeekHandle, SIGNAL(toggled(bool)), noteGraph, SLOT(setSeekHandleWrapToViewport(bool)));
	noteGraph->setSeekHandleWrapToViewport(ui.chkGrabSeekHandle->isChecked());
	connect(noteGraph, SIGNAL(analyzeProgress(int, int)), this, SLOT(analyzeProgress(int, int)));
	connect(noteGraph, SIGNAL(seeked(qint64)), player, SLOT(setPosition(qint64)));
	connect(noteGraph, &NoteGraphWidget::togglePlayback, this, &EditorApp::on_cmdPlay_clicked);
	connect(noteGraph, &NoteGraphWidget::seeked, this, &EditorApp::updateTimeLabel);
}

void EditorApp::updatedNotes()
{
	m_scrollBar->update();
}

void EditorApp::operationDone(const Operation &op)
{
	//std::cout << "Push op: " << op.dump() << std::endl;
	setWindowModified(true);
	opStack.push(op);
	updateMenuStates();
	redoStack.clear();
}

void EditorApp::statusBarMessage(const QString& message)
{
	statusBar()->showMessage(message);
}

void EditorApp::doOpStack()
{
	BusyDialog busy(this, 20);
	noteGraph->clearNotes();
	QString newMusic = "";
	OperationStack::iterator opit = opStack.begin();

	// Re-apply all operations in the stack
	while (opit != opStack.end()) {
		//std::cout << "Doing op: " << opit->dump() << std::endl;
		busy();
		bool erased = false;
		try {
			if (opit->op() == "META") {
				// META ops are handled differently:
				// They are run once and then removed from the stack.
				// They are written to disk when saving though.
				QString metakey = opit->s(1), metavalue = opit->s(2);
				opit = opStack.erase(opit);
				erased = true;
				if (metakey == "MUSICFILE") {
					newMusic = metavalue;
				} else if (metakey == "VIDEOFILE") {
					song->video = metavalue;
				} else if (metakey == "BPM") {
					std::cout << "BPM: " << metavalue.toDouble() << " from '" << metavalue.toStdString() << "'" << std::endl;
					song->bpm = metavalue.toDouble();
				} else if (metakey == "TITLE") {
					song->title = metavalue;
				} else if (metakey == "ARTIST") {
					song->artist = metavalue;
				} else if (metakey == "GENRE") {
					song->genre = metavalue;
				} else if (metakey == "DATE") {
					song->year = metavalue;
				} else throw std::runtime_error("Unknown META key " + metakey.toStdString());

				updateSongMeta(true);

			} else // Regular note operations
				noteGraph->doOperation(*opit, Operation::NO_EMIT | Operation::NO_UPDATE);
		} catch (std::exception& e) { std::cout << e.what() << std::endl; }

		if (!erased) {
			++opit;
			erased = false;
		}
	}

	noteGraph->updateNotes();
	noteGraph->startNotePixmapUpdates();
	if (!newMusic.isEmpty()) setMusic(newMusic);
	
	setVideo(song->video);
	setBPM(song->bpm);
	
	updateMenuStates();
}

void EditorApp::updateMenuStates()
{
	// File menu
	ui.actionSave->setEnabled(isWindowModified());
	// Edit menu
	ui.actionUndo->setEnabled(!opStack.isEmpty() && opStack.top().op() != "BLOCK");
	ui.actionRedo->setEnabled(!redoStack.isEmpty());
	bool hasSelectedNotes = (noteGraph && noteGraph->selectedNote());
	ui.actionCut->setEnabled(hasSelectedNotes);
	ui.actionCopy->setEnabled(hasSelectedNotes);
	ui.actionDelete->setEnabled(hasSelectedNotes);
	bool hasNotes = (noteGraph && !noteGraph->noteLabels().isEmpty());
	ui.actionSelectAll->setEnabled(hasNotes);
	ui.actionSelectAllAfter->setEnabled(hasSelectedNotes);
	bool zoom = (noteGraph && noteGraph->getZoomLevel() != 100);
	ui.actionResetZoom->setEnabled(zoom);
	// Window title
	updateTitle();
}

void EditorApp::updateTitle()
{
	// Project name
	QFileInfo finfo(projectFileName);
	QString proName = finfo.fileName().isEmpty() ? tr("Untitled") : finfo.fileName();
	// Zoom level
	QString zoom = "";
	if (noteGraph && noteGraph->getZoomLevel() != 100)
		zoom = " - " + QString::number(noteGraph->getZoomLevel()) + " %";
	// Set the title
	setWindowTitle(QString(PACKAGE) + " - " + proName + "[*]" + zoom);
}

void EditorApp::updateNoteInfo(NoteLabel *note)
{
	if (!note || !noteGraph || noteGraph->selectedNotes().size() > 1) {
		ui.cmdSplit->setEnabled(false);
		ui.cmdInsert->setEnabled(false);
		ui.lblCurrentSentence->setText(tr("Current phrase:") + " -");
		// The next ones are available also for multi-note selections, so let's not disable them
		if (!note || !noteGraph) {
			ui.cmbNoteType->setEnabled(false);
			ui.chkFloating->setEnabled(false);
			ui.chkLineBreak->setEnabled(false);
		}
	}
	if (note && noteGraph) {
		if (noteGraph->selectedNotes().size() == 1) {
			// These are only available for single note selections
			ui.cmdSplit->setEnabled(true);
			ui.cmdInsert->setEnabled(true);
			ui.lblCurrentSentence->setText(tr("Current phrase: ")
				+ "<small>" + noteGraph->getPrevSentence() + "</small> <b>" + noteGraph->getCurrentSentence() + "</b>");
		}
		// The next ones are available also for multi-note selections
		ui.cmbNoteType->setEnabled(true);
		ui.cmbNoteType->setCurrentIndex(note->note().getTypeInt());
		ui.chkFloating->setEnabled(true);
		ui.chkFloating->setChecked(note->isFloating());
		ui.chkLineBreak->setEnabled(true);
		ui.chkLineBreak->setChecked(note->note().lineBreak);
	}
	updateMenuStates();
	// Update piano (selection highlights)
	if (piano) piano->update();
}

void EditorApp::analyzeProgress(int value, int maximum)
{
	if (statusbarProgress) {
		if (value == maximum) {
			statusbarProgress->hide();
			statusbarButton->hide();
		} else {
			statusbarProgress->setMaximum(maximum);
			statusbarProgress->setValue(value);
			statusbarProgress->show();
			statusbarButton->show();
		}
	}

	if(m_scrollBarNeedUpdate) {
		if(noteGraph->getSongLengthInSeconds() > 10)
		{
			m_scrollBar->update();
			m_scrollBarNeedUpdate = false;
		}
	}
}



// File menu


void EditorApp::on_actionNew_triggered()
{
	if (promptSaving()) {
		player->setSource(QUrl());
		song.reset(new Song);
		setupNoteGraph();
		projectFileName = "";
		opStack.clear();
		redoStack.clear();
		updateNoteInfo(NULL);
		statusbarProgress->hide();
		statusbarButton->hide();
		ui.txtTitle->clear(); ui.txtArtist->clear(); ui.txtGenre->clear(); ui.txtYear->clear();
		ui.txtBPM->clear();
		ui.valMusicFile->clear();
		ui.valVideoFile->clear();
		synth.reset();
		updateTimeLabel(0);
		setWindowModified(false);
	}
	updateMenuStates();
}

void EditorApp::on_actionOpen_triggered()
{
	if (!promptSaving()) return;

	QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
			latestPath,
			tr("All supported formats") + " (*." + PROJECT_SAVE_FILE_EXTENSION + " *.xml *.mid *.ini *.txt *.lrc);;" +
			tr("Project files") +" (*." + PROJECT_SAVE_FILE_EXTENSION + ") ;;" +
			tr("SingStar XML") + " (*.xml);;" +
			tr("Frets on Fire MIDI") + " (*.mid *.ini);;" +
			tr("UltraStar TXT") + " (*.txt);;" +
			tr("LRC") + " (*.lrc);;" +
			tr("All files") + " (*)");

	if (!fileName.isNull()) openFile(fileName);
}

void EditorApp::openFile(QString fileName)
{
	if (!fileName.isNull()) {
		QFileInfo finfo(fileName);
		latestPath = finfo.path();
		try {
			if (finfo.suffix() == PROJECT_SAVE_FILE_EXTENSION) {
				if(noteGraph) noteGraph->reset();
				
				// Project file loading
				QFile f(fileName);
				if (f.open(QFile::ReadOnly)) {
					opStack.clear();
					QDataStream in(&f);
					quint32 magic; in >> magic;
					if (magic == PROJECT_SAVE_FILE_MAGIC) {
						quint32 version; in >> version;
						if (version == PROJECT_SAVE_FILE_VERSION) {
							in.setVersion(PROJECT_SAVE_FILE_STREAM_VERSION);
							while (!in.atEnd()) {
								Operation op;
								in >> op;
								//std::cout << "Loaded op: " << op.dump() << std::endl;
								opStack.push(op);
							}
							doOpStack();
							projectFileName = fileName;
							setWindowModified(false);
							updateNoteInfo(NULL); // Title bar
							if (noteGraph) noteGraph->scrollToFirstNote();
							addRecentFile(fileName);
						} else
							QMessageBox::critical(this, tr("Error opening file!"), tr("Unsupported project file version in %1").arg(fileName));
					} else
						QMessageBox::critical(this, tr("Error opening file!"), tr("File %1 doesn't look like a project file.").arg(fileName));
				} else
					QMessageBox::critical(this, tr("Error opening file!"), tr("Couldn't open file %1 for reading.").arg(fileName));

			} else {

				// Song import
				QString musicfile = song->music["EDITOR"]; // Preserve the music file
				song.reset(new Song(QString(finfo.path()+"/"), finfo.fileName()));
				const QString songMusic = song->music.value("background");
				const QString songVideo = song->video.isEmpty() ? QString() : song->path + song->video;
				song->music["EDITOR"] = musicfile;
				noteGraph->setLyrics(song->getVocalTrack());
				updateSongMeta(true);
				// Load the audio/video referenced by the song when nothing is loaded yet
				if (musicfile.isEmpty() && !songMusic.isEmpty() && QFileInfo::exists(songMusic)) {
					setMusic(songMusic);
					statusBarMessage(tr("Loaded %1 with its music %2").arg(finfo.fileName(), QFileInfo(songMusic).fileName()));
				}
				if (!songVideo.isEmpty() && QFileInfo::exists(songVideo)) setVideo(songVideo);
				addRecentFile(fileName);
			}
		} catch (const std::exception& e) {
			QMessageBox::critical(this, tr("Error loading file!"), e.what());
		}
	}
	
	m_scrollBarNeedUpdate = true;
}

void EditorApp::on_actionSave_triggered()
{
	saveCurrentProject();
}

void EditorApp::on_actionSaveAs_triggered()
{
	saveProjectAs();
}

bool EditorApp::saveCurrentProject()
{
	if (projectFileName.isEmpty()) return saveProjectAs();
	return saveProject(projectFileName);
}

bool EditorApp::saveProjectAs()
{
	QString fileName = QFileDialog::getSaveFileName(this, tr("Save Project"),
			latestPath,
			tr("Project files") + " (*." + PROJECT_SAVE_FILE_EXTENSION + ");;" +
			tr("All files") + " (*)");
	if (fileName.isEmpty()) return false;
	// Add the correct suffix if it is missing
	QFileInfo finfo(fileName);
	latestPath = finfo.path();
	if (finfo.suffix() != PROJECT_SAVE_FILE_EXTENSION)
		fileName += "." + PROJECT_SAVE_FILE_EXTENSION;
	return saveProject(fileName);
}

bool EditorApp::promptSaving()
{
	updateSongMeta(); // Make sure the stuff in textboxes is updated
	if (isWindowModified()) {
		QMessageBox::StandardButton b = QMessageBox::question(this, tr("Unsaved changes"),
			tr("There are unsaved changes, which would be lost. Save now?"),
			QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
		switch(b) {
		case QMessageBox::Yes:
			return saveCurrentProject(); // Cancelling the save dialog must not discard changes
		case QMessageBox::No:
			return true;
		default:
			return false;
		}
	}
	return true;
}

namespace {
	/// Format a BPM value with up to three decimals, locale independent (e.g. 120, 120.05)
	QString toQString(double d) {
		if (!std::isfinite(d)) d = 0.0;
		QString s = QString::number(d, 'f', 3);
		while (s.endsWith('0')) s.chop(1);
		if (s.endsWith('.')) s.chop(1);
		return s;
	}
}

bool EditorApp::saveProject(QString fileName)
{
	updateSongMeta(); // Make sure the stuff in textboxes is included
	QSaveFile f(fileName); // Atomic: a failed save never truncates the previous project
	bool ok = false;
	if (f.open(QFile::WriteOnly)) {
		QDataStream out(&f);
		out.setVersion(PROJECT_SAVE_FILE_STREAM_VERSION);
		out << PROJECT_SAVE_FILE_MAGIC << PROJECT_SAVE_FILE_VERSION;

		// Notes
		foreach (Operation op, opStack)
			out << op;

		// Song metadata
		out << Operation("META", "TITLE", song->title)
			<< Operation("META", "ARTIST", song->artist)
			<< Operation("META", "GENRE", song->genre)
			<< Operation("META", "DATE", song->year)
			<< Operation("META", "MUSICFILE", song->music["EDITOR"])
			<< Operation("META", "VIDEOFILE", song->video)
			<< Operation("META", "BPM", toQString(song->bpm));

		ok = out.status() == QDataStream::Ok && f.commit();
	}
	if (ok) {
		projectFileName = fileName;
		setWindowModified(false);
		addRecentFile(fileName);
		statusBarMessage(tr("Saved %1").arg(QDir::toNativeSeparators(fileName)));
	} else
		QMessageBox::critical(this, tr("Error saving file!"), tr("Couldn't save the project to %1:\n%2").arg(fileName, f.errorString()));
	updateMenuStates();
	return ok;
}

void EditorApp::exportSong(QString format, QString dialogTitle)
{
	QString path = QFileDialog::getExistingDirectory(this, dialogTitle, latestPath);
	if (!path.isNull()) {
		latestPath = path;
		// Sync notes
		if (noteGraph) song->insertVocalTrack(TrackName::LEAD_VOCAL, noteGraph->getVocalTrack());
		// Pick exporter
		try {
			if (format == "XML") SingStarXMLWriter(*song.data(), path);
			else if (format == "TXT") UltraStarTXTWriter(*song.data(), path);
			else if (format == "INI") FoFMIDIWriter(*song.data(), path);
			else if (format == "LRC") LRCWriter(*song.data(), path, false);
			else if (format == "ENHANCED LRC") LRCWriter(*song.data(), path, true);
			else if (format == "SMM") SMMWriter(*song.data(), path);
		} catch (const std::exception& e) {
			QMessageBox::critical(this, tr("Error exporting song!"), e.what());
		}
	}
}

void EditorApp::on_actionSingStarXML_triggered() { exportSong("XML", tr("Export SingStar XML")); }

void EditorApp::on_actionUltraStarTXT_triggered() { exportSong("TXT", tr("Export UltraStar TXT")); }

void EditorApp::on_actionFoFMIDI_triggered() { exportSong("INI", tr("Export Frets on Fire MIDI")); }

void EditorApp::on_actionLRC_triggered() { exportSong("LRC", tr("Export LRC")); }

void EditorApp::on_actionEnhanced_LRC_triggered() { exportSong("ENHANCED LRC", tr("Export Enhanced LRC")); }

void EditorApp::on_actionSoramimiTXT_triggered() { exportSong("SMM", tr("Export Soramimi TXT")); }


void EditorApp::on_actionLyricsToFile_triggered()
{
	QString fileName = QFileDialog::getSaveFileName(this, tr("Export to plain text lyrics"), latestPath);
	if (!fileName.isNull()) {
		QFile f(fileName);
		QFileInfo finfo(f); latestPath = finfo.path();
		if (f.open(QFile::WriteOnly | QFile::Truncate)) {
			QTextStream out(&f);
			out << noteGraph->dumpLyrics();
		} else
			QMessageBox::critical(this, tr("Error saving file!"), tr("Couldn't open file %1 for writing.").arg(fileName));
	}
}

void EditorApp::on_actionLyricsToClipboard_triggered()
{
	QApplication::clipboard()->setText(noteGraph->dumpLyrics());
}

void EditorApp::on_actionExit_triggered()
{
	close();
}



// Edit menu


void EditorApp::on_actionUndo_triggered()
{
	if (opStack.isEmpty())
		return;
	if (opStack.top().op() == "BLOCK") {
		updateMenuStates();
		return;
	} else if (opStack.top().op() == "COMBINER") {
		// Special handling to add the ops in the right order
		try {
			int count = opStack.top().i(1);
			int start = opStack.size() - count - 1;
			for (int i = start; i < start + count; ++i) {
				redoStack.push(opStack.at(i));
			}
			opStack.remove(start, count);
		} catch (std::runtime_error&) {
			QMessageBox::critical(this, tr("Error!"), tr("Corrupted undo stack."));
		}
	}
	redoStack.push(opStack.top());
	opStack.pop();
	doOpStack();
}

void EditorApp::on_actionRedo_triggered()
{
	if (redoStack.isEmpty())
		return;
	else if (redoStack.top().op() == "COMBINER") {
		// Special handling to add the ops in the right order
		try {
			int count = redoStack.top().i(1);
			int start = redoStack.size() - count - 1;
			for (int i = start; i < start + count; ++i) {
				opStack.push(redoStack.at(i));
			}
			redoStack.remove(start, count);
		} catch (std::runtime_error&) {
			QMessageBox::critical(this, tr("Error!"), tr("Corrupted redo stack."));
		}
	}
	opStack.push(redoStack.top());
	redoStack.pop();
	doOpStack();
}

void EditorApp::on_actionDelete_triggered()
{
	if (noteGraph) noteGraph->del(noteGraph->selectedNote());
}

void EditorApp::on_actionSelectAll_triggered()
{
	if (noteGraph) noteGraph->selectAll();
}

void EditorApp::on_actionSelectAllAfter_triggered()
{
	if (noteGraph) noteGraph->selectAllAfter();
}

void EditorApp::on_actionAntiAliasing_toggled(bool checked)
{
	QSettings settings; // Default QSettings parameters given in main()
	settings.setValue("anti-aliasing", checked);
}



// Insert menu


void EditorApp::setMusic(QString filepath, bool primary)
{
	ui.valMusicFile->setText(filepath);
	song->music[primary ? "EDITOR" : "ADDITIONAL"] = filepath;
	setWindowModified(true);
	updateMenuStates();
	if (primary) {
		// Metadata is updated when it becomes available (signal)
		player->setSource(QUrl::fromLocalFile(filepath));
		noteGraph->updateMusicPos(0, false);
		// Fire up analyzer
		noteGraph->analyzeMusic(filepath);
	} else noteGraph->analyzeMusic(filepath, 1);
}

void EditorApp::setVideo(QString filepath)
{
	ui.valVideoFile->setText(filepath);
	song->video = filepath;
	setWindowModified(true);
	updateMenuStates();
}

void EditorApp::setBPM(double bpm)
{
	ui.txtBPM->setText(toQString(bpm));
	song->bpm = bpm;
	setWindowModified(true);
	updateMenuStates();
}


void EditorApp::on_actionMusicFile_triggered()
{
	QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
			latestPath,
			tr("Music files") + " (*.mp3 *.ogg *.wav *.wma *.flac)");

	if (!fileName.isNull()) {
		QFileInfo finfo(fileName); latestPath = finfo.path();
		setMusic(fileName);
	}
}

void EditorApp::chooseVideoFile()
{
	QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
			latestPath,
			tr("Video files") + " (*.avi *.mpg *.mpeg *.flv *.mov *.mp4 *.mkv *.m4v)");

	if (!fileName.isNull()) {
		QFileInfo finfo(fileName); latestPath = finfo.path();
		setVideo(fileName);
	}
}

void EditorApp::on_actionAdditionalMusicFile_triggered()
{
	// FIXME: Duplication with on_actionMusicFile_triggered()
	QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
			latestPath,
			tr("Music files") + " (*.mp3 *.ogg *.wav *.wma *.flac)");

	if (!fileName.isNull()) {
		QFileInfo finfo(fileName); latestPath = finfo.path();
		setMusic(fileName, false);
	}
}

void EditorApp::on_actionLyricsFromFile_triggered()
{
	if ((noteGraph && noteGraph->noteLabels().empty())
		|| QMessageBox::question(this, tr("Replace lyrics"),
			tr("Loading lyrics from a file will replace the existing ones. Continue?"),
			QMessageBox::Ok | QMessageBox::Cancel)
		== QMessageBox::Ok)
	{
		QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
				latestPath,
				tr("Text files (*.txt)"));

		if (!fileName.isNull()) {
			QFile file(fileName);
			QFileInfo finfo(file); latestPath = finfo.path();
			if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
				return;

			QString text = TextCodecSelector::readAllAndHandleEncoding(file, this);
			if (text != "") {
				if (SongParser::looksLikeSongFile(text)
					&& QMessageBox::question(this, tr("Song file detected"),
						tr("The file you are opening doesn't look like plain text lyrics, but rather an actual song file. Would you like to reload it as such?"),
						QMessageBox::Yes | QMessageBox::No)
					== QMessageBox::Yes)
				{
					openFile(fileName);
				} else noteGraph->setLyrics(text);
			}
		}
	}
}

void EditorApp::on_actionLyricsFromClipboard_triggered()
{
	const QClipboard *clipboard = QApplication::clipboard();
	const QMimeData *mimeData = clipboard->mimeData();

	if (mimeData->hasText() && !mimeData->text().isEmpty()) {
		QString text = mimeData->text();
		if ((noteGraph && noteGraph->noteLabels().empty())
			|| QMessageBox::question(this, tr("Replace lyrics"),
				tr("Pasting lyrics from clipboard will replace the existing ones. Continue?"),
				QMessageBox::Ok | QMessageBox::Cancel)
			== QMessageBox::Ok)
		{
			noteGraph->setLyrics(text);
		}
	} else {
		QMessageBox::warning(this, tr("No text to paste"), tr("No suitable data on the clipboard."));
	}
}

void EditorApp::on_actionLyricsFromLRCFile_triggered()
{
	QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"),
		latestPath,
		tr("LRC/Soramimi timecodes") + " (*.lrc *.txt)");
	openFile(fileName);
}


// View menu


void EditorApp::on_actionZoomIn_triggered()
{
	if (noteGraph) noteGraph->zoom(1.0);
}

void EditorApp::on_actionZoomOut_triggered()
{
	if (noteGraph) noteGraph->zoom(-1.0);
}

void EditorApp::on_actionResetZoom_triggered()
{
	if (noteGraph) noteGraph->zoom(getNaN());
}



// Help menu


void EditorApp::on_actionGettingStarted_triggered()
{
	if (!gettingStarted) gettingStarted = new GettingStartedDialog(this);
	gettingStarted->show();
}

void EditorApp::on_actionWhatsThis_triggered()
{
	QWhatsThis::enterWhatsThisMode();
}

void EditorApp::on_actionAboutQt_triggered()
{
	QApplication::aboutQt();
}

void EditorApp::on_actionAbout_triggered()
{
	AboutDialog aboutDialog(this);
	aboutDialog.exec();
}



// Misc stuff


void EditorApp::updateSongMeta(bool readFromSongToUI)
{
	if (!song) return;

	if (!readFromSongToUI) {
		if (ui.txtTitle->text() != song->title) {
			song->title = ui.txtTitle->text();
		}
		if (ui.txtArtist->text() != song->artist) {
			song->artist = ui.txtArtist->text();
		}
		if (ui.txtGenre->text() != song->genre) {
			song->genre = ui.txtGenre->text();
		}
		if (ui.txtYear->text() != song->year) {
			song->year = ui.txtYear->text();
		}
		const auto bpm = ui.txtBPM->text().toDouble(); 
		if (bpm != song->bpm)
			song->bpm = bpm;
	} else {
		if (!song->title.isEmpty()) ui.txtTitle->setText(song->title);
		if (!song->artist.isEmpty()) ui.txtArtist->setText(song->artist);
		if (!song->genre.isEmpty()) ui.txtGenre->setText(song->genre);
		if (!song->year.isEmpty()) ui.txtYear->setText(song->year);
		
		ui.txtBPM->setText(toQString(song->bpm));
	}
}

void EditorApp::metaDataChanged()
{
	if (player) {
		const QMediaMetaData md = player->metaData();
		const QString title = md.stringValue(QMediaMetaData::Title);
		QString artist = md.stringValue(QMediaMetaData::AlbumArtist);
		if (artist.isEmpty()) artist = md.stringValue(QMediaMetaData::ContributingArtist);
		const QString genre = md.stringValue(QMediaMetaData::Genre);
		const QDateTime date = md.value(QMediaMetaData::Date).toDateTime();
		if (!title.isEmpty()) song->title = title;
		if (!artist.isEmpty()) song->artist = artist;
		if (!genre.isEmpty()) song->genre = genre;
		if (date.isValid()) song->year = QString::number(date.date().year());
		updateSongMeta(true);
	}
}

void EditorApp::playButton()
{
	if (player && player->playbackState() == QMediaPlayer::PlayingState) {
		ui.cmdPlay->setText(tr("Pause (P)"));
		ui.cmdPlay->setIcon(QIcon::fromTheme("media-playback-pause", QIcon(":/icons/media-playback-pause.png")));
		ui.cmdPlay->setShortcut(QKeySequence("P"));
		if (actionPlay) {
			actionPlay->setText(tr("Pause"));
			actionPlay->setIcon(ui.cmdPlay->icon());
		}
		if (ui.chkSynth->isChecked()) on_chkSynth_clicked(true);
	} else {
		ui.cmdPlay->setText(tr("Play (P)"));
		ui.cmdPlay->setIcon(QIcon::fromTheme("media-playback-start", QIcon(":/icons/media-playback-start.png")));
		ui.cmdPlay->setShortcut(QKeySequence("P"));
		if (actionPlay) {
			actionPlay->setText(tr("Play"));
			actionPlay->setIcon(ui.cmdPlay->icon());
		}
		on_chkSynth_clicked(false);
	}
}

void EditorApp::on_chkSynth_clicked(bool checked)
{
	if (checked && player && player->playbackState() == QMediaPlayer::PlayingState) {
		synth.reset(new Synth);
		connect(synth.data(), SIGNAL(playBuffer(QByteArray)), this, SLOT(playBuffer(QByteArray)));
		if (audioOutput) audioOutput->setVolume(0.66f);
	} else if (!checked) {
		synth.reset();
		if (audioOutput) audioOutput->setVolume(1.0f);
	}
}

void EditorApp::on_cmdPlay_clicked()
{
	if (player) {
		if (player->source().isEmpty()) {
			on_actionMusicFile_triggered();
		} else {
			if (player->playbackState() == QMediaPlayer::PlayingState) player->pause();
			else player->play();
		}
	}
}

void EditorApp::audioTick(qint64 time)
{
	updateTimeLabel(time);
	if (noteGraph && player)
		noteGraph->updateMusicPos(time, (player->playbackState() == QMediaPlayer::PlayingState ? true : false));

	if (noteGraph && synth) {
		// Here we create some notes for the synthesizer to use.
		// We don't simply pass the whole list because then there
		// would be two threads working on the same list.
		SynthNotes notes;
		const NoteLabels &nls = noteGraph->noteLabels();
		int numberOfNotesToPass = 12;
		for (NoteLabels::const_iterator it = nls.begin(); it != nls.end() && numberOfNotesToPass > 0; ++it) {
			if ((*it)->note().begin >= time / 1000.0) {
				notes.push_back(SynthNote((*it)->note()));
				--numberOfNotesToPass;
			}
		}
		synth->tick(time, player ? player->playbackRate() : 1.0, notes);
	}
}

void EditorApp::playerStateChanged(QMediaPlayer::PlaybackState state)
{
	playButton();
	if (state != QMediaPlayer::PlayingState) {
		noteGraph->stopMusic();
	} else if (!noteGraph->selectedNote() && !noteGraph->noteLabels().isEmpty()) {
		noteGraph->selectNote(noteGraph->noteLabels().front());
	}
}

void EditorApp::playerError(QMediaPlayer::Error, const QString& errorString)
{
	QString errst(tr("Error playing audio!"));
	errst += " " + errorString;
	QMessageBox::critical(this, tr("Playback error"), errst);
}

void EditorApp::playbackRateChanged(qreal rate)
{
	if (noteGraph) noteGraph->playbackRateChanged(rate);
}

void EditorApp::playBuffer(const QByteArray& buffer)
{
	if (bufferPlayers[currentBufferPlayer]->play(buffer))
		currentBufferPlayer = (currentBufferPlayer+1) % 2;
}


void EditorApp::on_txtTitle_editingFinished() { updateSongMeta(); }
void EditorApp::on_txtArtist_editingFinished() { updateSongMeta(); }
void EditorApp::on_txtGenre_editingFinished() { updateSongMeta(); }
void EditorApp::on_txtYear_editingFinished() { updateSongMeta(); }
void EditorApp::on_txtBPM_editingFinished() { updateSongMeta(); }

void EditorApp::on_cmdSplit_clicked()
{
	if (noteGraph) noteGraph->split(noteGraph->selectedNote());
}

void EditorApp::on_cmdInsert_clicked()
{
	if (noteGraph && noteGraph->selectedNote()) noteGraph->createNote(noteGraph->selectedNote()->note().end);
}

void EditorApp::on_cmbNoteType_activated(int index)
{
	if (noteGraph) noteGraph->setType(noteGraph->selectedNote(), index);
}

void EditorApp::on_chkFloating_clicked(bool checked)
{
	if (noteGraph) noteGraph->setFloating(noteGraph->selectedNote(), checked);
}

void EditorApp::on_chkLineBreak_clicked(bool checked)
{
	if (noteGraph) noteGraph->setLineBreak(noteGraph->selectedNote(), checked);
}

void EditorApp::highlightLabel(QString id)
{
	clearLabelHighlights();

	// Set correct tab
	if (id == "SONG") ui.tabWidget->setCurrentIndex(1);
	else ui.tabWidget->setCurrentIndex(0);

	// Color the labels
	if (id == "TIMING") {
		Theme::setHighlighted(ui.lblPlayback, true);
		Theme::setHighlighted(ui.lblTiming, true);
	} else if (id == "TUNING") {
		Theme::setHighlighted(ui.lblTools, true);
		Theme::setHighlighted(ui.lblNoteProperties, true);
	}

	// Clear highlights after a while
	QTimer::singleShot(4000, this, SLOT(clearLabelHighlights()));
}

void EditorApp::clearLabelHighlights()
{
	for (QWidget* w: {ui.lblPlayback, ui.lblTiming, ui.lblTools, ui.lblNoteProperties})
		Theme::setHighlighted(w, false);
}

void EditorApp::closeEvent(QCloseEvent *event)
{
	if (promptSaving()) event->accept();
	else event->ignore();
	writeSettings();
}

void EditorApp::readSettings()
{
	QSettings settings; // Default QSettings parameters given in main()
	// Read values
	QPoint pos = settings.value("pos", QPoint()).toPoint();
	QSize size = settings.value("size", QSize(800, 600)).toSize();
	bool maximized = settings.value("maximized", false).toBool();
	bool aa = settings.value("anti-aliasing", true).toBool();
	latestPath = settings.value("latestpath", QDir::homePath()).toString();
	// Apply them
	if (!pos.isNull()) move(pos);
	resize(size);
	if (maximized) showMaximized();
	ui.actionAntiAliasing->setChecked(aa);
 }

void EditorApp::writeSettings()
 {
	QSettings settings; // Default QSettings parameters given in main()
	settings.setValue("pos", pos());
	settings.setValue("size", size());
	settings.setValue("maximized", isMaximized());
	settings.setValue("anti-aliasing", ui.actionAntiAliasing->isChecked());
	settings.setValue("latestpath", latestPath);
 }



void EditorApp::setupToolBar()
{
	QToolBar* tb = addToolBar(tr("Main"));
	tb->setObjectName("mainToolBar");
	tb->setMovable(false);
	tb->setIconSize(QSize(20, 20));
	tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
	tb->addAction(ui.actionNew);
	tb->addAction(ui.actionOpen);
	tb->addAction(ui.actionSave);
	tb->addSeparator();
	tb->addAction(ui.actionUndo);
	tb->addAction(ui.actionRedo);
	tb->addSeparator();
	actionPlay = tb->addAction(ui.cmdPlay->icon(), tr("Play"));
	actionPlay->setToolTip(tr("Play / pause (Space in the note graph, P anywhere)"));
	connect(actionPlay, &QAction::triggered, this, &EditorApp::on_cmdPlay_clicked);
	timeLabel = new QLabel(this);
	timeLabel->setObjectName("timeLabel");
	timeLabel->setToolTip(tr("Playback position / song length"));
	QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
	mono.setPointSizeF(QFont().pointSizeF() * 1.1);
	timeLabel->setFont(mono);
	timeLabel->setContentsMargins(10, 0, 10, 0);
	tb->addWidget(timeLabel);
	updateTimeLabel(0);
	tb->addSeparator();
	tb->addAction(ui.actionZoomOut);
	tb->addAction(ui.actionResetZoom);
	tb->addAction(ui.actionZoomIn);
	tb->addSeparator();
	tb->addAction(ui.actionMusicFile);
	tb->addAction(ui.actionLyricsFromFile);
	QToolButton* exportButton = new QToolButton(this);
	exportButton->setIcon(QIcon::fromTheme("document-export", QIcon::fromTheme("document-save-as", QIcon(":/icons/document-save-as.png"))));
	exportButton->setToolTip(tr("Export the song"));
	exportButton->setMenu(ui.menuExport);
	exportButton->setPopupMode(QToolButton::InstantPopup);
	tb->addWidget(exportButton);
}

void EditorApp::updateTimeLabel(qint64 position)
{
	if (!timeLabel) return;
	auto fmt = [](qint64 ms) {
		ms = std::max<qint64>(0, ms);
		return QString("%1:%2.%3").arg(ms / 60000).arg((ms / 1000) % 60, 2, 10, QChar('0')).arg((ms / 100) % 10);
	};
	const qint64 duration = player ? player->duration() : 0;
	timeLabel->setText(fmt(position) + " / " + (duration > 0 ? fmt(duration) : QString("-:--.-")));
}

void EditorApp::setupRecentFiles()
{
	recentMenu = new QMenu(tr("Open &recent"), this);
	recentMenu->setIcon(ui.actionOpen->icon());
	// Right below "Open..."
	const QList<QAction*> actions = ui.menuFile->actions();
	const int openIndex = actions.indexOf(ui.actionOpen);
	QAction* before = (openIndex >= 0 && openIndex + 1 < actions.size()) ? actions[openIndex + 1] : ui.actionSave;
	ui.menuFile->insertMenu(before, recentMenu);
	updateRecentMenu();
}

void EditorApp::addRecentFile(const QString& fileName)
{
	QSettings settings;
	QStringList files = settings.value("recentFiles").toStringList();
	const QString path = QFileInfo(fileName).absoluteFilePath();
	files.removeAll(path);
	files.prepend(path);
	while (files.size() > 10) files.removeLast();
	settings.setValue("recentFiles", files);
	updateRecentMenu();
}

void EditorApp::updateRecentMenu()
{
	if (!recentMenu) return;
	recentMenu->clear();
	const QStringList files = QSettings().value("recentFiles").toStringList();
	int n = 0;
	for (const QString& f: files) {
		if (!QFileInfo::exists(f)) continue;
		QAction* a = recentMenu->addAction(QString("&%1  %2").arg(++n % 10).arg(QFileInfo(f).fileName()));
		a->setStatusTip(QDir::toNativeSeparators(f));
		a->setToolTip(QDir::toNativeSeparators(f));
		connect(a, &QAction::triggered, this, [this, f] { if (promptSaving()) openFile(f); });
	}
	if (recentMenu->isEmpty()) recentMenu->addAction(tr("(none)"))->setEnabled(false);
	else {
		recentMenu->addSeparator();
		connect(recentMenu->addAction(tr("Clear list")), &QAction::triggered, this, [this] {
			QSettings().remove("recentFiles");
			updateRecentMenu();
		});
	}
}

namespace {
	// File types accepted when dropped on the window (lookup only, never shown)
	const QStringList audioSuffixes = { "aac", "flac", "m4a", "mp3", "oga", "ogg", "opus", "wav", "wma" };
	const QStringList videoSuffixes = { "avi", "flv", "m4v", "mkv", "mov", "mp4", "mpeg", "mpg", "webm" };
	const QStringList songSuffixes = { "ini", "lrc", "mid", "txt", "xml" };
}

void EditorApp::dragEnterEvent(QDragEnterEvent *event)
{
	if (!event->mimeData()->hasUrls()) return;
	for (const QUrl& url: event->mimeData()->urls()) {
		const QString suffix = QFileInfo(url.toLocalFile()).suffix().toLower();
		if (audioSuffixes.contains(suffix) || videoSuffixes.contains(suffix) || songSuffixes.contains(suffix)
		  || suffix == PROJECT_SAVE_FILE_EXTENSION) {
			event->acceptProposedAction();
			return;
		}
	}
}

void EditorApp::dropEvent(QDropEvent *event)
{
	event->acceptProposedAction();
	// Process songs first so that a dropped music file is not replaced by the song's own
	QList<QUrl> urls = event->mimeData()->urls();
	std::stable_sort(urls.begin(), urls.end(), [](QUrl const& a, QUrl const& b) {
		auto isAudio = [](QUrl const& u) { return audioSuffixes.contains(QFileInfo(u.toLocalFile()).suffix().toLower()); };
		return !isAudio(a) && isAudio(b);
	});
	for (const QUrl& url: urls) openDroppedFile(url.toLocalFile());
}

void EditorApp::openDroppedFile(const QString& fileName)
{
	if (fileName.isEmpty()) return;
	QFileInfo finfo(fileName);
	const QString suffix = finfo.suffix().toLower();
	latestPath = finfo.path();
	if (audioSuffixes.contains(suffix)) {
		setMusic(fileName);
	} else if (videoSuffixes.contains(suffix)) {
		setVideo(fileName);
	} else if (suffix == PROJECT_SAVE_FILE_EXTENSION) {
		if (promptSaving()) openFile(fileName);
	} else if (suffix == "txt") {
		// Song file or plain lyrics?
		QFile file(fileName);
		if (!file.open(QIODevice::ReadOnly)) return;
		const QString text = TextCodecSelector::readAllAndHandleEncoding(file, this);
		if (SongParser::looksLikeSongFile(text)) openFile(fileName);
		else if (noteGraph && (noteGraph->noteLabels().empty()
		  || QMessageBox::question(this, tr("Replace lyrics"), tr("Do you wish to replace the existing lyrics?"),
		    QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok))
			noteGraph->setLyrics(text);
	} else if (songSuffixes.contains(suffix)) {
		openFile(fileName);
	}
}

AboutDialog::AboutDialog(QWidget* parent)
	: QDialog(parent)
{
	setupUi(this);
	setWindowTitle(tr("About %1").arg(PACKAGE));
	// Setup About tab
	lblName->setText(PACKAGE);
	lblVersion->setText(QString(tr("Version: ")) + VERSION);

	// Populate Authors tab
	{
		QFile f(":/docs/Authors.txt");
		if (f.open(QIODevice::ReadOnly)) txtAuthors->setPlainText(QString::fromUtf8(f.readAll()));
	}
	// Populate License text
	{
		QFile f(":/docs/License.txt");
		if (f.open(QIODevice::ReadOnly)) txtLicense->setPlainText(QString::fromUtf8(f.readAll()));
	}

	connect(cmdClose, SIGNAL(clicked()), this, SLOT(accept()));
	setModal(true);
}



void EditorApp::updatePiano(int)
{
	if (piano) piano->update();
}

Piano::Piano(QWidget *parent): QWidget(parent), m_player(new BufferPlayer(this))
{
	setMouseTracking(true);
	setFixedWidth(52);
	setToolTip(tr("Click a key to hear its pitch"));
}

void Piano::setNoteGraph(NoteGraphWidget *ngw, QScrollArea *scroller)
{
	m_ngw = ngw;
	m_scroller = scroller;
	update();
}

int Piano::contentOffset() const
{
	// Piano y of the note graph's y = 0
	if (!m_scroller || !m_scroller->widget()) return 0;
	return m_scroller->widget()->mapTo(window(), QPoint()).y() - mapTo(window(), QPoint()).y();
}

QRect Piano::visibleArea() const
{
	if (!m_scroller) return rect();
	const int top = m_scroller->viewport()->mapTo(window(), QPoint()).y() - mapTo(window(), QPoint()).y();
	return QRect(0, top, width(), m_scroller->viewport()->height());
}

int Piano::noteAt(int y) const
{
	return int(std::lround((NoteGraphWidget::Height - (y - contentOffset())) / 16.0));
}

void Piano::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	const QRect area = visibleArea();
	painter.fillRect(rect(), palette().color(QPalette::Window));
	painter.setClipRect(area);
	painter.setRenderHint(QPainter::Antialiasing);

	MusicalScale scale;
	const int offset = contentOffset();
	const int w = width();
	const QColor white(0xd9, 0xdc, 0xe3), black(0x24, 0x27, 0x2e), seam(0x9a, 0xa0, 0xad);
	QFont font = painter.font();
	font.setPointSizeF(font.pointSizeF() * 0.75);
	painter.setFont(font);

	// Which notes are selected in the graph
	QSet<int> selected;
	if (m_ngw) for (const NoteLabel* nl: m_ngw->selectedNotes()) selected.insert(nl->note().note);

	for (int n = 0; n < NoteGraphWidget::NoteCount; ++n) {
		const int yc = offset + NoteGraphWidget::Height - 16 * n;
		const QRect row(0, yc - 8, w, 16);
		if (!row.intersects(area)) continue;
		QColor highlight;
		if (n == m_hover) highlight = Theme::accent();
		else if (selected.contains(n)) highlight = Theme::selection();
		// Piano roll style: every row is a white key, sharps add a black key on the left
		painter.fillRect(row, white);
		if (scale.isSharp(n)) {
			painter.setPen(Qt::NoPen);
			painter.setBrush(highlight.isValid() ? highlight.darker(130) : black);
			painter.drawRoundedRect(QRectF(-3, row.top() + 1, w * 0.62 + 3, 14), 3, 3);
		} else if (highlight.isValid()) {
			QColor h = highlight; h.setAlpha(170);
			painter.fillRect(row, h);
		}
		// Seams between two adjacent white keys (B|C and E|F)
		const int pc = n % 12;
		if (pc == 0 || pc == 5) {
			painter.setPen(QPen(seam, 1));
			painter.drawLine(0, row.bottom(), w, row.bottom());
		}
		if (pc == 0) {
			painter.setPen(QColor(0x45, 0x4a, 0x55));
			painter.drawText(row.adjusted(0, 0, -4, 0), Qt::AlignRight | Qt::AlignVCenter, Theme::noteName(n));
		}
	}
	// Edge towards the graph
	painter.setClipping(false);
	painter.setPen(QPen(Theme::octaveLine(), 1));
	painter.drawLine(w - 1, area.top(), w - 1, area.bottom());
}

void Piano::mousePressEvent(QMouseEvent *event)
{
	if (!m_player || !visibleArea().contains(event->position().toPoint())) return;
	const int n = noteAt(int(event->position().y()));
	if (n < 0 || n >= NoteGraphWidget::NoteCount) return; // Clicked outside the piano's keys
	QByteArray ba;
	Synth::createBuffer(ba, n, 0.4);
	m_player->play(ba);
}

void Piano::mouseMoveEvent(QMouseEvent *event)
{
	const int n = visibleArea().contains(event->position().toPoint()) ? noteAt(int(event->position().y())) : -1;
	if (n != m_hover) {
		m_hover = n;
		if (n >= 0 && n < NoteGraphWidget::NoteCount) setToolTip(Theme::noteName(n));
		update();
	}
}

void Piano::leaveEvent(QEvent*)
{
	m_hover = -1;
	update();
}

void EditorApp::on_sliderPlaybackRate_valueChanged(int value)
{
	qreal playbackRate = value / 100.0; //qreal is actually a double
	player->setPlaybackRate(playbackRate);
	ui.labelPlayBackRate->setText(tr("Playback rate: ") + QString::number(playbackRate));
}


