# Helper functions for Windows installation

function Test-WingetInstalled {
    <#
    .SYNOPSIS
    Check if winget is installed
    #>
    try {
        $null = Get-Command winget -ErrorAction Stop
        return $true
    } catch {
        return $false
    }
}

function Test-CommandInstalled {
    <#
    .SYNOPSIS
    Check if a command is available
    #>
    param(
        [string]$Command
    )

    try {
        $null = Get-Command $Command -ErrorAction Stop
        return $true
    } catch {
        return $false
    }
}

function Install-WithWinget {
    <#
    .SYNOPSIS
    Install a package using winget
    #>
    param(
        [string]$PackageId,
        [string]$Name
    )

    Write-Host "Installing $Name..." -ForegroundColor Cyan
    $result = winget install -e --id $PackageId --accept-package-agreements --accept-source-agreements

    if ($LASTEXITCODE -eq 0) {
        Write-Host "$Name installed successfully!" -ForegroundColor Green
        return $true
    } else {
        Write-Warning "$Name installation may have failed. Exit code: $LASTEXITCODE"
        return $false
    }
}

function Add-FirewallRule {
    <#
    .SYNOPSIS
    Add a Windows Defender Firewall rule for the server
    #>
    param(
        [int]$Port,
        [string]$RuleName = "3DS Webcam Bridge"
    )

    Write-Host "Checking firewall rules..." -ForegroundColor Cyan

    # Check if rule already exists
    $existingRule = Get-NetFirewallRule -DisplayName $RuleName -ErrorAction SilentlyContinue

    if ($existingRule) {
        Write-Host "Firewall rule already exists." -ForegroundColor Yellow
        return $true
    }

    try {
        New-NetFirewallRule `
            -DisplayName $RuleName `
            -Direction Inbound `
            -Protocol TCP `
            -LocalPort $Port `
            -Action Allow `
            -Profile Private,Domain `
            -ErrorAction Stop | Out-Null

        Write-Host "Firewall rule added successfully!" -ForegroundColor Green
        return $true
    } catch {
        Write-Warning "Failed to add firewall rule: $_"
        Write-Warning "You may need to manually add a firewall rule for port $Port"
        return $false
    }
}

function Test-IsAdmin {
    <#
    .SYNOPSIS
    Check if running as administrator
    #>
    $currentUser = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($currentUser)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

Export-ModuleMember -Function Test-WingetInstalled, Test-CommandInstalled, Install-WithWinget, Add-FirewallRule, Test-IsAdmin
