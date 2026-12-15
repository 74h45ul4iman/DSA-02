# md2docx.ps1 - turns the report source (reports/REPORT_FINAL.md) into a Word file with no extra software
# (this PC has no Word, Pandoc, Node or Python). A .docx is a zip of XML parts; this script writes them.
# Usage (repo root):  .\tools\md2docx.ps1 reports\REPORT_FINAL.md reports\TheGodExperiment_Report.docx
# Markup it understands (a small Markdown subset):
#   %T title / %S subtitle line (centred title page)  \newpage  # H1  ## H2  blank-line paragraphs
#   - bullets  1. numbered  | pipe | tables |  ``` code ```  **bold**  `code`
#   ![caption](png path){full|lens}  full = whole window, lens = the right half (the DSA Lens) only
# A4, 1-inch margins, Calibri 11 pt, page numbers in the footer (not on the title page).
# Complexity: O(size of the text + images). Who uses it: Phase 5 report only.
param([string]$In = 'reports\REPORT_FINAL.md', [string]$Out = 'reports\TheGodExperiment_Report.docx')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
$utf8 = New-Object System.Text.UTF8Encoding($false)
$inFull = (Resolve-Path $In).Path
$inDir = Split-Path $inFull
$lines = [System.IO.File]::ReadAllLines($inFull, $utf8)

$TEXTW = 9026                       # A4 width 11906 - 2 x 1440 margins, in twentieths of a point
$EMU = 914400                       # per inch
function Esc([string]$s) { return $s.Replace('&', '&amp;').Replace('<', '&lt;').Replace('>', '&gt;').Replace('"', '&quot;') }

function Runs([string]$text, [string]$extra = '') {
    $sb = New-Object System.Text.StringBuilder
    foreach ($part in [regex]::Split($text, '(\*\*[^*]+\*\*|`[^`]+`)')) {
        if ($part -eq '') { continue }
        $rpr = $extra
        $t = $part
        if ($part.StartsWith('**') -and $part.EndsWith('**') -and $part.Length -gt 4) { $rpr += '<w:b/>'; $t = $part.Substring(2, $part.Length - 4) }
        elseif ($part.StartsWith('`') -and $part.EndsWith('`') -and $part.Length -gt 2) {
            $rpr += '<w:rFonts w:ascii="Consolas" w:hAnsi="Consolas" w:cs="Consolas"/><w:sz w:val="19"/>'; $t = $part.Substring(1, $part.Length - 2) }
        $rp = ''
        if ($rpr) { $rp = '<w:rPr>' + $rpr + '</w:rPr>' }
        $null = $sb.Append('<w:r>' + $rp + '<w:t xml:space="preserve">' + (Esc $t) + '</w:t></w:r>')
    }
    return $sb.ToString()
}
function Para([string]$style, [string]$runs, [string]$ppr = '') {
    $ps = ''
    if ($style) { $ps = '<w:pStyle w:val="' + $style + '"/>' }
    return '<w:p><w:pPr>' + $ps + $ppr + '</w:pPr>' + $runs + '</w:p>'
}
function PngSize([string]$path) {
    $b = [System.IO.File]::ReadAllBytes($path)
    $w = ([int]$b[16] -shl 24) -bor ([int]$b[17] -shl 16) -bor ([int]$b[18] -shl 8) -bor [int]$b[19]
    $h = ([int]$b[20] -shl 24) -bor ([int]$b[21] -shl 16) -bor ([int]$b[22] -shl 8) -bor [int]$b[23]
    return @($w, $h)
}

$body = New-Object System.Text.StringBuilder
$images = New-Object System.Collections.ArrayList
$numLists = 0
$figure = 0
$para = New-Object System.Collections.ArrayList
function Flush {
    if ($script:para.Count -gt 0) { $null = $script:body.Append((Para '' (Runs ($script:para -join ' ')))); $script:para.Clear() }
}

$i = 0
while ($i -lt $lines.Count) {
    $l = $lines[$i]
    if ($l.Trim() -eq '') { Flush; $i++; continue }
    if ($l -eq '\newpage') { Flush; $null = $body.Append('<w:p><w:r><w:br w:type="page"/></w:r></w:p>'); $i++; continue }
    if ($l.StartsWith('%T ')) { Flush; $null = $body.Append((Para 'Title' (Runs $l.Substring(3)))); $i++; continue }
    if ($l.StartsWith('%S')) { Flush; $null = $body.Append((Para 'Subtitle' (Runs $l.Substring(2).Trim()))); $i++; continue }
    if ($l.StartsWith('## ')) { Flush; $null = $body.Append((Para 'Heading2' (Runs $l.Substring(3)))); $i++; continue }
    if ($l.StartsWith('# ')) { Flush; $null = $body.Append((Para 'Heading1' (Runs $l.Substring(2)))); $i++; continue }
    if ($l.StartsWith('```')) {
        Flush; $i++
        $code = New-Object System.Collections.ArrayList
        while ($i -lt $lines.Count -and -not $lines[$i].StartsWith('```')) { $null = $code.Add($lines[$i]); $i++ }
        $i++
        for ($k = 0; $k -lt $code.Count; $k++) {
            $last = if ($k -eq $code.Count - 1) { '<w:spacing w:after="160"/>' } else { '<w:keepNext/>' }
            $null = $body.Append((Para 'Code' "<w:r><w:t xml:space=`"preserve`">$(Esc $code[$k])</w:t></w:r>" $last))
        }
        continue
    }
    if ($l -match '^!\[(.*)\]\((.*)\)\{(full|lens)\}\s*$') {
        Flush
        $cap = $Matches[1]; $png = [System.IO.Path]::GetFullPath((Join-Path $inDir $Matches[2])); $mode = $Matches[3]
        $figure++
        $null = $images.Add($png)
        $n = $images.Count
        $wh = PngSize $png
        if ($mode -eq 'lens') {            # right half, without the title bar + menu (70 px) and the status bar (20 px)
            $l0 = 50000; $t0 = [int](70 * 100000 / $wh[1]); $b0 = [int](20 * 100000 / $wh[1])
            $visW = $wh[0] / 2; $visH = $wh[1] * (100000 - $t0 - $b0) / 100000; $inches = 4.0
        } else { $l0 = 0; $t0 = 0; $b0 = 0; $visW = $wh[0]; $visH = $wh[1]; $inches = 6.27 }
        $cx = [int64]($inches * $EMU); $cy = [int64]($cx * $visH / $visW)
        $pic = "<w:r><w:drawing><wp:inline distT=`"0`" distB=`"0`" distL=`"0`" distR=`"0`"><wp:extent cx=`"$cx`" cy=`"$cy`"/>" +
               "<wp:docPr id=`"$n`" name=`"Figure $figure`" descr=`"$(Esc $cap)`"/><wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=`"1`"/></wp:cNvGraphicFramePr>" +
               "<a:graphic><a:graphicData uri=`"http://schemas.openxmlformats.org/drawingml/2006/picture`"><pic:pic>" +
               "<pic:nvPicPr><pic:cNvPr id=`"$n`" name=`"image$n.png`"/><pic:cNvPicPr/></pic:nvPicPr>" +
               "<pic:blipFill><a:blip r:embed=`"rIdImg$n`"/><a:srcRect l=`"$l0`" t=`"$t0`" r=`"0`" b=`"$b0`"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>" +
               "<pic:spPr><a:xfrm><a:off x=`"0`" y=`"0`"/><a:ext cx=`"$cx`" cy=`"$cy`"/></a:xfrm><a:prstGeom prst=`"rect`"><a:avLst/></a:prstGeom>" +
               "<a:ln w=`"6350`"><a:solidFill><a:srgbClr val=`"BFBFBF`"/></a:solidFill></a:ln></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>"
        $null = $body.Append((Para 'Figure' $pic))
        $null = $body.Append((Para 'Caption' ((Runs "Figure $figure." '<w:b/>') + (Runs " $cap"))))
        $i++; continue
    }
    if ($l.StartsWith('|')) {
        Flush
        $rows = New-Object System.Collections.ArrayList
        while ($i -lt $lines.Count -and $lines[$i].StartsWith('|')) {
            if ($lines[$i] -notmatch '^\|[\s\-:|]+\|\s*$') {
                $cells = $lines[$i].Trim().Trim('|').Split('|') | ForEach-Object { $_.Trim() }
                $null = $rows.Add(@($cells))
            }
            $i++
        }
        $cols = $rows[0].Count
        $weights = @(); $total = 0
        for ($c = 0; $c -lt $cols; $c++) {
            $len = 0
            foreach ($r in $rows) { if ($c -lt $r.Count) { $len = [Math]::Max($len, [Math]::Min(48, $r[$c].Length)) } }
            $wgt = [Math]::Max(7, $len); $weights += $wgt; $total += $wgt
        }
        $widths = @(); $sum = 0
        for ($c = 0; $c -lt $cols; $c++) { $w = [int]($TEXTW * $weights[$c] / $total); if ($c -eq $cols - 1) { $w = $TEXTW - $sum }; $widths += $w; $sum += $w }
        $null = $body.Append("<w:tbl><w:tblPr><w:tblStyle w:val=`"ReportTable`"/><w:tblW w:w=`"$TEXTW`" w:type=`"dxa`"/><w:tblLayout w:type=`"fixed`"/></w:tblPr><w:tblGrid>")
        foreach ($w in $widths) { $null = $body.Append("<w:gridCol w:w=`"$w`"/>") }
        $null = $body.Append('</w:tblGrid>')
        for ($r = 0; $r -lt $rows.Count; $r++) {
            $head = $r -eq 0
            $null = $body.Append("<w:tr>$(if ($head) { '<w:trPr><w:tblHeader/><w:cantSplit/></w:trPr>' } else { '<w:trPr><w:cantSplit/></w:trPr>' })")
            for ($c = 0; $c -lt $cols; $c++) {
                $txt = if ($c -lt $rows[$r].Count) { $rows[$r][$c] } else { '' }
                $shd = if ($head) { '<w:shd w:val="clear" w:color="auto" w:fill="DCEBF7"/>' } else { '' }
                $null = $body.Append("<w:tc><w:tcPr><w:tcW w:w=`"$($widths[$c])`" w:type=`"dxa`"/>$shd</w:tcPr>")
                $null = $body.Append((Para 'TableText' (Runs $txt $(if ($head) { '<w:b/>' } else { '' })) $(if ($head) { '<w:keepNext/>' } else { '' })))
                $null = $body.Append('</w:tc>')
            }
            $null = $body.Append('</w:tr>')
        }
        $null = $body.Append('</w:tbl>')
        $null = $body.Append((Para '' '' '<w:spacing w:after="60"/>'))
        continue
    }
    if ($l -match '^- (.*)$') {
        Flush
        while ($i -lt $lines.Count -and $lines[$i] -match '^- (.*)$') {
            $item = $Matches[1]; $i++
            while ($i -lt $lines.Count -and $lines[$i] -match '^\s{2,}\S' ) { $item += ' ' + $lines[$i].Trim(); $i++ }
            $null = $body.Append((Para 'ListParagraph' (Runs $item) '<w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr>'))
        }
        continue
    }
    if ($l -match '^\d+\. (.*)$') {
        Flush
        $numLists++
        $numId = $numLists + 1
        while ($i -lt $lines.Count -and $lines[$i] -match '^\d+\. (.*)$') {
            $item = $Matches[1]; $i++
            $null = $body.Append((Para 'ListParagraph' (Runs $item) "<w:numPr><w:ilvl w:val=`"0`"/><w:numId w:val=`"$numId`"/></w:numPr>"))
        }
        continue
    }
    $null = $para.Add($l.Trim()); $i++
}
Flush

$W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
$document = "<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><w:document $W " +
    'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" ' +
    'xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture"><w:body>' + $body.ToString() +
    '<w:sectPr><w:footerReference w:type="default" r:id="rIdFooter"/><w:pgSz w:w="11906" w:h="16838"/>' +
    '<w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="708" w:footer="708" w:gutter="0"/><w:titlePg/></w:sectPr></w:body></w:document>'

$styles = @"
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:styles $W>
<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Calibri" w:cs="Calibri"/><w:sz w:val="22"/><w:szCs w:val="22"/><w:lang w:val="en-GB"/></w:rPr></w:rPrDefault>
<w:pPrDefault><w:pPr><w:spacing w:after="120" w:line="276" w:lineRule="auto"/></w:pPr></w:pPrDefault></w:docDefaults>
<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/><w:qFormat/><w:pPr><w:jc w:val="both"/></w:pPr></w:style>
<w:style w:type="paragraph" w:styleId="Title"><w:name w:val="Title"/><w:basedOn w:val="Normal"/><w:qFormat/><w:pPr><w:jc w:val="center"/><w:spacing w:before="3600" w:after="360"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri Light" w:hAnsi="Calibri Light"/><w:b/><w:color w:val="1F4E79"/><w:sz w:val="60"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Subtitle"><w:name w:val="Subtitle"/><w:basedOn w:val="Normal"/><w:qFormat/><w:pPr><w:jc w:val="center"/><w:spacing w:before="0" w:after="120"/></w:pPr><w:rPr><w:color w:val="404040"/><w:sz w:val="26"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:keepLines/><w:jc w:val="left"/><w:spacing w:before="360" w:after="120"/><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:rFonts w:ascii="Calibri Light" w:hAnsi="Calibri Light"/><w:b/><w:color w:val="1F4E79"/><w:sz w:val="32"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:keepLines/><w:jc w:val="left"/><w:spacing w:before="240" w:after="80"/><w:outlineLvl w:val="1"/></w:pPr><w:rPr><w:b/><w:color w:val="2E75B6"/><w:sz w:val="26"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Figure"><w:name w:val="Figure"/><w:basedOn w:val="Normal"/><w:pPr><w:keepNext/><w:jc w:val="center"/><w:spacing w:before="120" w:after="60" w:line="240" w:lineRule="auto"/></w:pPr></w:style>
<w:style w:type="paragraph" w:styleId="Caption"><w:name w:val="caption"/><w:basedOn w:val="Normal"/><w:qFormat/><w:pPr><w:jc w:val="left"/><w:spacing w:before="0" w:after="240" w:line="240" w:lineRule="auto"/><w:ind w:left="567" w:right="567"/></w:pPr><w:rPr><w:color w:val="404040"/><w:sz w:val="19"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Code"><w:name w:val="Code"/><w:basedOn w:val="Normal"/><w:pPr><w:jc w:val="left"/><w:spacing w:before="0" w:after="0" w:line="240" w:lineRule="auto"/><w:ind w:left="170"/><w:shd w:val="clear" w:color="auto" w:fill="F2F2F2"/></w:pPr><w:rPr><w:rFonts w:ascii="Consolas" w:hAnsi="Consolas" w:cs="Consolas"/><w:sz w:val="17"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="TableText"><w:name w:val="Table Text"/><w:basedOn w:val="Normal"/><w:pPr><w:jc w:val="left"/><w:spacing w:before="20" w:after="20" w:line="240" w:lineRule="auto"/></w:pPr><w:rPr><w:sz w:val="19"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="ListParagraph"><w:name w:val="List Paragraph"/><w:basedOn w:val="Normal"/><w:pPr><w:spacing w:after="60"/><w:ind w:left="720"/></w:pPr></w:style>
<w:style w:type="table" w:styleId="ReportTable"><w:name w:val="Report Table"/><w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/><w:left w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/><w:bottom w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/><w:right w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/><w:insideH w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/><w:insideV w:val="single" w:sz="4" w:space="0" w:color="9DC3E6"/></w:tblBorders><w:tblCellMar><w:left w:w="80" w:type="dxa"/><w:right w:w="80" w:type="dxa"/></w:tblCellMar></w:tblPr></w:style>
</w:styles>
"@

$nums = New-Object System.Text.StringBuilder
$null = $nums.Append("<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><w:numbering $W>")
$null = $nums.Append('<w:abstractNum w:abstractNumId="0"><w:multiLevelType w:val="singleLevel"/><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="bullet"/><w:lvlText w:val="&#8226;"/><w:lvlJc w:val="left"/><w:pPr><w:ind w:left="720" w:hanging="360"/></w:pPr></w:lvl></w:abstractNum>')
$null = $nums.Append('<w:abstractNum w:abstractNumId="1"><w:multiLevelType w:val="singleLevel"/><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/><w:lvlJc w:val="left"/><w:pPr><w:ind w:left="720" w:hanging="360"/></w:pPr></w:lvl></w:abstractNum>')
$null = $nums.Append('<w:num w:numId="1"><w:abstractNumId w:val="0"/></w:num>')
for ($k = 1; $k -le $numLists; $k++) {
    $null = $nums.Append("<w:num w:numId=`"$($k + 1)`"><w:abstractNumId w:val=`"1`"/><w:lvlOverride w:ilvl=`"0`"><w:startOverride w:val=`"1`"/></w:lvlOverride></w:num>")
}
$null = $nums.Append('</w:numbering>')

$footer = "<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><w:ftr $W><w:p><w:pPr><w:jc w:val=`"center`"/></w:pPr>" +
    '<w:r><w:rPr><w:sz w:val="18"/></w:rPr><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:rPr><w:sz w:val="18"/></w:rPr><w:instrText xml:space="preserve"> PAGE </w:instrText></w:r>' +
    '<w:r><w:rPr><w:sz w:val="18"/></w:rPr><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:rPr><w:sz w:val="18"/></w:rPr><w:t>1</w:t></w:r><w:r><w:rPr><w:sz w:val="18"/></w:rPr><w:fldChar w:fldCharType="end"/></w:r></w:p></w:ftr>'
$settings = "<?xml version=`"1.0`" encoding=`"UTF-8`" standalone=`"yes`"?><w:settings $W><w:defaultTabStop w:val=`"720`"/><w:compat><w:compatSetting w:name=`"compatibilityMode`" w:uri=`"http://schemas.microsoft.com/office/word`" w:val=`"15`"/></w:compat></w:settings>"
$types = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">' +
    '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/>' +
    '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>' +
    '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>' +
    '<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>' +
    '<Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/>' +
    '<Override PartName="/word/footer1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"/>' +
    '<Override PartName="/docProps/core.xml" ContentType="application/vnd.openxmlformats-package.core-properties+xml"/></Types>'
$rootRels = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">' +
    '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>' +
    '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/></Relationships>'
$R = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'
$docRels = New-Object System.Text.StringBuilder
$null = $docRels.Append('<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">')
$null = $docRels.Append("<Relationship Id=`"rIdStyles`" Type=`"$R/styles`" Target=`"styles.xml`"/><Relationship Id=`"rIdNum`" Type=`"$R/numbering`" Target=`"numbering.xml`"/>")
$null = $docRels.Append("<Relationship Id=`"rIdSettings`" Type=`"$R/settings`" Target=`"settings.xml`"/><Relationship Id=`"rIdFooter`" Type=`"$R/footer`" Target=`"footer1.xml`"/>")
for ($k = 1; $k -le $images.Count; $k++) { $null = $docRels.Append("<Relationship Id=`"rIdImg$k`" Type=`"$R/image`" Target=`"media/image$k.png`"/>") }
$null = $docRels.Append('</Relationships>')
$core = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?><cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" ' +
    'xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:dcterms="http://purl.org/dc/terms/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">' +
    '<dc:title>The God Experiment: final report</dc:title><dc:creator>Yasin</dc:creator></cp:coreProperties>'

$parts = [ordered]@{
    '[Content_Types].xml' = $types; '_rels/.rels' = $rootRels; 'docProps/core.xml' = $core
    'word/document.xml' = $document; 'word/styles.xml' = $styles; 'word/numbering.xml' = $nums.ToString()
    'word/settings.xml' = $settings; 'word/footer1.xml' = $footer; 'word/_rels/document.xml.rels' = $docRels.ToString()
}
foreach ($k in $parts.Keys) { $null = [xml]$parts[$k] }          # every part must be well-formed XML

$outFull = [System.IO.Path]::GetFullPath((Join-Path (Get-Location) $Out))
if (Test-Path $outFull) { Remove-Item $outFull }
$fs = [System.IO.File]::Open($outFull, 'CreateNew')
$zip = New-Object System.IO.Compression.ZipArchive($fs, [System.IO.Compression.ZipArchiveMode]::Create)
foreach ($k in $parts.Keys) {
    $e = $zip.CreateEntry($k)
    $s = $e.Open(); $bytes = $utf8.GetBytes($parts[$k]); $s.Write($bytes, 0, $bytes.Length); $s.Dispose()
}
for ($k = 1; $k -le $images.Count; $k++) {
    $e = $zip.CreateEntry("word/media/image$k.png")
    $s = $e.Open(); $bytes = [System.IO.File]::ReadAllBytes($images[$k - 1]); $s.Write($bytes, 0, $bytes.Length); $s.Dispose()
}
$zip.Dispose(); $fs.Dispose()
$words = ([regex]::Matches(($lines -join ' '), '\S+')).Count
"wrote $Out : $figure figures, $numLists numbered lists, ~$words words, {0:N0} bytes" -f (Get-Item $outFull).Length
