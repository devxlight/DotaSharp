$ErrorActionPreference = 'Stop'
dotnet publish examples/HelloPlugin -c Release -o build/sample/addons/dotasharp/plugins/HelloPlugin
if ($LASTEXITCODE) { exit $LASTEXITCODE }
dotnet publish tests/Fixtures/Fixture -c Release -o build/first
if ($LASTEXITCODE) { exit $LASTEXITCODE }
dotnet publish tests/Fixtures/Fixture -c Release -o build/second -p:Variant=SECOND
if ($LASTEXITCODE) { exit $LASTEXITCODE }
dotnet run --project tests/Managed -c Release -- plugins
exit $LASTEXITCODE
