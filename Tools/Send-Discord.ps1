# Posts a message to the Discord webhook in UNCHANGED_DISCORD_WEBHOOK.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Send-Discord.ps1 -Message "text"
# Exit codes: 0 sent, 1 send failed, 2 webhook not configured. Never prints the webhook URL.

param(
    [Parameter(Mandatory = $true)][string]$Message,
    [switch]$DryRun
)

$MaxLength = 2000  # Discord's limit for message content

# a shell started before the variable was saved does not inherit it, so also read the user scope directly
$Webhook = $env:UNCHANGED_DISCORD_WEBHOOK
if (-not $Webhook) { $Webhook = [Environment]::GetEnvironmentVariable('UNCHANGED_DISCORD_WEBHOOK', 'User') }

if ($Message.Length -gt $MaxLength) { $Message = $Message.Substring(0, $MaxLength - 3) + '...' }

# empty parse list: text in a message must not ping anyone
$Body = @{ content = $Message; allowed_mentions = @{ parse = @() } } | ConvertTo-Json -Compress -Depth 3
$Bytes = [Text.Encoding]::UTF8.GetBytes($Body)

if ($DryRun) {
    Write-Output $Body
    exit 0
}

if (-not $Webhook) {
    Write-Output "UNCHANGED_DISCORD_WEBHOOK is not set; nothing sent."
    exit 2
}

if ($Webhook -notmatch '^https://(ptb\.|canary\.)?discord(app)?\.com/api/webhooks/') {
    Write-Output "UNCHANGED_DISCORD_WEBHOOK is not a Discord webhook URL; nothing sent."
    exit 2
}

[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
try {
    Invoke-RestMethod -Method Post -Uri $Webhook -ContentType 'application/json; charset=utf-8' -Body $Bytes -TimeoutSec 15 | Out-Null
} catch {
    $Status = $_.Exception.Response.StatusCode.value__
    Write-Output "Discord send failed (HTTP status: $Status)."
    exit 1
}

Write-Output "Sent."
exit 0
