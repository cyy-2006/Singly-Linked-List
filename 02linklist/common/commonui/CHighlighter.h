#ifndef CHIGHLIGHTER_H
#define CHIGHLIGHTER_H

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QRegularExpression>

class CHighlighter : public QSyntaxHighlighter
{
	Q_OBJECT

public:
	explicit CHighlighter(QTextDocument *parent = nullptr);

protected:
	void highlightBlock(const QString &text) override;

private:
	struct HighlightRule {
		QRegularExpression pattern;
		QTextCharFormat format;
	};
	QVector<HighlightRule> rules;

	QTextCharFormat keywordFormat;
	QTextCharFormat typeFormat;
	QTextCharFormat macroFormat;
	QTextCharFormat functionFormat;
	QTextCharFormat numberFormat;
	QTextCharFormat stringFormat;
	QTextCharFormat commentFormat;
	QTextCharFormat multiLineCommentFormat;
	QTextCharFormat operatorFormat;
	QTextCharFormat bracketFormat;        // 新增
	QTextCharFormat punctuationFormat;    // 新增
};

#endif // CHIGHLIGHTER_H
