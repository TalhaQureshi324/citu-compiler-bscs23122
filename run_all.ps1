param(
    [string]$Program = "program3.citu",
    [string]$OutDir = "results"
)

if (-not (Test-Path $Program)) {
    Write-Host "Source file not found: $Program"
    exit 1
}
if (-not (Test-Path ".\lexer.exe")) {
    Write-Host "Tools not built. Run the g++ commands from README.md first."
    exit 1
}
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Path $OutDir | Out-Null

$stages = @(
    @{ Name = "Lexer";     Exe = "lexer.exe";             Args = @($Program, "$OutDir\1_tokens.tsv");                Report = "1_lexer_report.txt";    Artifact = "1_tokens.tsv" },
    @{ Name = "Parser";    Exe = "parser.exe";            Args = @($Program, "$OutDir\2_ast.txt", "$OutDir\2_parse_tree.txt"); Report = "2_parser_report.txt";   Artifact = "2_ast.txt + 2_parse_tree.txt" },
    @{ Name = "Semantic";  Exe = "semantic_analyzer.exe"; Args = @($Program, "$OutDir\3_symbols.tsv");              Report = "3_semantic_report.txt"; Artifact = "3_symbols.tsv" },
    @{ Name = "Code Gen";  Exe = "codegen.exe";           Args = @($Program, "$OutDir\4_ir.tac");                   Report = "4_codegen_report.txt";  Artifact = "4_ir.tac" },
    @{ Name = "Optimizer"; Exe = "optimizer.exe";         Args = @("$OutDir\4_ir.tac", "$OutDir\5_optimized.tac");  Report = "5_optimizer_report.txt"; Artifact = "5_optimized.tac" },
    @{ Name = "Exe Gen"; Exe = "exegen.exe";            Args = @("$OutDir\5_optimized.tac", "$OutDir\6_program.obj"); Report = "6_exegen_report.txt"; Artifact = "6_program.obj" },
    @{ Name = "Linker"; Exe = "linker.exe";            Args = @("$OutDir\6_program.obj", "$OutDir\7_program.bc"); Report = "7_linker_report.txt";  Artifact = "7_program.bc" },
    @{ Name = "Asm Gen"; Exe = "asmgen.exe";            Args = @("$OutDir\5_optimized.tac", "$OutDir\8_program.asm"); Report = "8_asmgen_report.txt"; Artifact = "8_program.asm" }
)

Write-Host "Citu compiler pipeline - source: $Program - results folder: $OutDir"
$lines = @()
$failed = $false
$totalMs = 0
foreach ($st in $stages) {
    if ($failed) {
        $lines += ("SKIP  {0}   pipeline stopped earlier" -f $st.Name)
        continue
    }
    Write-Host ""
    Write-Host ("==> {0}" -f $st.Name)
    $t = Measure-Command { cmd /c ".\$($st.Exe) $($st.Args -join ' ') 2>&1" | Tee-Object -FilePath "$OutDir\$($st.Report)" | Out-Host }
    $ms = [int]$t.TotalMilliseconds
    $totalMs += $ms
    if ($LASTEXITCODE -eq 0) {
        $lines += ("OK    {0}   {1} ms   -> {2}" -f $st.Name, $ms, $st.Artifact)
    }
    else {
        $lines += ("FAIL  {0}   {1} ms   see {2}" -f $st.Name, $ms, $st.Report)
        $failed = $true
    }
}
$lines += ""
if ($failed) {
    $lines += "PIPELINE FAILED - see the reports above."
}
else {
    $lines += ("PIPELINE OK - 8 stages completed in {0} ms. All artifacts are in the {1} folder." -f $totalMs, $OutDir)
}
$lines | Out-File "$OutDir\summary.txt" -Encoding utf8
$lines | Out-Host
if ($failed) { exit 1 } else { exit 0 }
