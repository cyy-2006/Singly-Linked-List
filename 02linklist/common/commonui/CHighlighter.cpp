#include "chighlighter.h"

CHighlighter::CHighlighter(QTextDocument *parent)
	: QSyntaxHighlighter(parent)
{
	// ========== 1. 关键字高亮 (现代深蓝色) ==========
	keywordFormat.setForeground(QColor("#1565C0"));  // Material Design Blue 800
	keywordFormat.setFontWeight(QFont::Bold);
	QStringList keywords = {
		"int", "float", "double", "char", "void", "return", "if", "else", "for", "while", "do",
		"switch", "case", "break", "continue", "struct", "union", "typedef", "static", "const",
		"goto", "sizeof", "volatile", "enum", "extern", "inline", "restrict", "default", "_Atomic",
		"_Bool", "_Complex", "_Generic", "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local"
	};
	for (const QString &keyword : keywords) {
		rules.append({ QRegularExpression("\\b" + keyword + "\\b"), keywordFormat });
	}

	// ========== 2. 类型高亮 (现代深青色) ==========
	typeFormat.setForeground(QColor("#00695C"));  // Material Design Teal 800
	typeFormat.setFontItalic(true);
	typeFormat.setFontWeight(QFont::Medium);
	QStringList types = { "FILE", "size_t", "ssize_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t",
						 "int8_t", "int16_t", "int32_t", "int64_t", "time_t" };
	for (const QString &type : types) {
		rules.append({ QRegularExpression("\\b" + type + "\\b"), typeFormat });
	}

	// ========== 3. 宏定义 (现代深红色) ==========
	macroFormat.setForeground(QColor("#D32F2F"));  // Material Design Red 700
	macroFormat.setFontWeight(QFont::Bold);
	rules.append({ QRegularExpression("^#\\s*(define|include|ifdef|ifndef|endif|pragma)\\b"), macroFormat });

	// ========== 4. 函数名高亮 (现代深紫色) ==========
	functionFormat.setForeground(QColor("#7B1FA2"));  // Material Design Purple 800
	functionFormat.setFontWeight(QFont::Bold);
	rules.append({ QRegularExpression("\\b[A-Za-z_][A-Za-z0-9_]*\\s*(?=\\()"), functionFormat });

	// ========== 5. 数字高亮 (现代深橙色) ==========
	numberFormat.setForeground(QColor("#F57C00"));  // Material Design Orange 800
	numberFormat.setFontWeight(QFont::Medium);
	rules.append({ QRegularExpression("\\b[0-9]+\\b"), numberFormat });
	rules.append({ QRegularExpression("\\b[0-9]+\\.[0-9]+\\b"), numberFormat });
	rules.append({ QRegularExpression("\\b0x[0-9A-Fa-f]+\\b"), numberFormat });  // 十六进制

	// ========== 6. 字符串高亮 (现代深绿色) ==========
	stringFormat.setForeground(QColor("#388E3C"));  // Material Design Green 700
	rules.append({ QRegularExpression("\".*?\""), stringFormat });
	rules.append({ QRegularExpression("'.*?'"), stringFormat });

	// ========== 7. 注释高亮 (现代中灰色) ==========
	commentFormat.setForeground(QColor("#616161"));  // Material Design Grey 700
	commentFormat.setFontItalic(true);
	rules.append({ QRegularExpression("//[^\n]*"), commentFormat });

	// 多行注释
	multiLineCommentFormat.setForeground(QColor("#616161"));
	multiLineCommentFormat.setFontItalic(true);

	// ========== 8. 运算符高亮 (现代深灰色) ==========
	operatorFormat.setForeground(QColor("#424242"));  // Material Design Grey 800
	operatorFormat.setFontWeight(QFont::Medium);
	QString operators = R"([\+\-\*/%=<>&|^!~]+)";
	rules.append({ QRegularExpression(operators), operatorFormat });

	// ========== 9. 括号高亮 (现代中性色) ==========
	bracketFormat.setForeground(QColor("#37474F"));  // Material Design Blue Grey 800
	bracketFormat.setFontWeight(QFont::Bold);
	rules.append({ QRegularExpression("[\\(\\)\\[\\]\\{\\}]"), bracketFormat });

	// ========== 10. 分号和逗号 (细节色) ==========
	punctuationFormat.setForeground(QColor("#546E7A"));  // Material Design Blue Grey 600
	rules.append({ QRegularExpression("[;,]"), punctuationFormat });
}

// 多行注释处理
void CHighlighter::highlightBlock(const QString &text)
{
	for (const HighlightRule &rule : qAsConst(rules)) {
		QRegularExpressionMatchIterator matchIterator = rule.pattern.globalMatch(text);
		while (matchIterator.hasNext()) {
			QRegularExpressionMatch match = matchIterator.next();
			setFormat(match.capturedStart(), match.capturedLength(), rule.format);
		}
	}

	// ========== 处理多行注释 ==========
	setCurrentBlockState(0);
	int startIndex = (previousBlockState() != 1) ? text.indexOf(QRegularExpression("/\\*")) : 0;
	while (startIndex >= 0) {
		int endIndex = text.indexOf(QRegularExpression("\\*/"), startIndex);
		int commentLength = (endIndex == -1) ? text.length() - startIndex : endIndex - startIndex + 2;
		setFormat(startIndex, commentLength, multiLineCommentFormat);
		setCurrentBlockState((endIndex == -1) ? 1 : 0);
		startIndex = text.indexOf(QRegularExpression("/\\*"), startIndex + commentLength);
	}
}