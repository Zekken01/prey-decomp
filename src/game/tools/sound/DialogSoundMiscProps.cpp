#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "../../sys/win32/rc/SoundEditor_resource.h"

#include "DialogSoundMiscProps.h"

CDialogSoundMiscProps::CDialogSoundMiscProps(CWnd* pParent /*=NULL*/)
	: CDialog(CDialogSoundMiscProps::IDD, pParent)
	, useRandomDelay(false)
	, minDelay(0.0f)
	, maxDelay(0.0f)
	, useRandomVolume(false)
	, minVolume(0)
	, maxVolume(0)
	, useRandomPosition(false)
	, minRadius(0.0f)
	, maxRadius(0.0f)
{
}

void CDialogSoundMiscProps::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Check(pDX, IDC_CHECK_RANDOMDELAY, (int &)useRandomDelay);
	DDX_Text(pDX, IDC_EDIT_MINDELAY, minDelay);
	DDX_Text(pDX, IDC_EDIT_MAXDELAY, maxDelay);
	DDX_Check(pDX, IDC_CHECK_RANDOMVOLUME, (int &)useRandomVolume);
	DDX_Text(pDX, IDC_EDIT_MINVOLUME, minVolume);
	DDX_Text(pDX, IDC_EDIT_MAXVOLUME, maxVolume);
	DDX_Check(pDX, IDC_CHECK_RANDOMPOSITION, (int &)useRandomPosition);
	DDX_Text(pDX, IDC_EDIT_MINRADIUS, minRadius);
	DDX_Text(pDX, IDC_EDIT_MAXRADIUS, maxRadius);
}

BEGIN_MESSAGE_MAP(CDialogSoundMiscProps, CDialog)
	ON_WM_CLOSE()
	ON_BN_CLICKED(IDC_CHECK_RANDOMDELAY, OnCheckRandomDelay)
	ON_BN_CLICKED(IDC_CHECK_RANDOMVOLUME, OnCheckRandomVolume)
	ON_BN_CLICKED(IDC_CHECK_RANDOMPOSITION, OnCheckRandomPosition)
	ON_BN_CLICKED(IDC_BTN_APPLY_MISCPROPS, OnBtnApply)
END_MESSAGE_MAP()

void CDialogSoundMiscProps::OnClose()
{
	CDialog::OnClose();
}

void CDialogSoundMiscProps::Set( const idDict *source )
{
	if ( source ) {
		useRandomDelay = source->GetBool( "s_useRandomDelay" );
		minDelay = source->GetFloat( "s_minDelay" );
		maxDelay = source->GetFloat( "s_maxDelay" );
		useRandomVolume = source->GetBool( "s_useRandomVolume" );
		minVolume = source->GetInt( "s_minVolume", source->GetString( "s_volume" ) );
		maxVolume = source->GetInt( "s_maxVolume", source->GetString( "s_volume" ) );
		useRandomPosition = source->GetBool( "s_useRandomPosition" );
		minRadius = source->GetFloat( "s_minRadius" );
		maxRadius = source->GetFloat( "s_maxRadius" );
		UpdateData( FALSE );

		OnCheckRandomDelay();
		OnCheckRandomVolume();
		OnCheckRandomPosition();
		UpdateData( FALSE );
	}
}

void CDialogSoundMiscProps::Get( idDict *source )
{
	UpdateData( TRUE );
	if ( source == NULL ) {
		return;
	}

	source->SetBool( "s_useRandomDelay", useRandomDelay );
	source->SetFloat( "s_minDelay", minDelay );
	source->SetFloat( "s_maxDelay", maxDelay );
	source->SetBool( "s_useRandomVolume", useRandomVolume );
	source->SetInt( "s_minVolume", minVolume );
	source->SetInt( "s_maxVolume", maxVolume );
	source->SetBool( "s_useRandomPosition", useRandomPosition );
	source->SetFloat( "s_minRadius", minRadius );
	source->SetFloat( "s_maxRadius", maxRadius );
}

void CDialogSoundMiscProps::OnCheckRandomDelay()
{
	CWnd *minWnd = GetDlgItem( IDC_EDIT_MINDELAY );
	CWnd *maxWnd = GetDlgItem( IDC_EDIT_MAXDELAY );

	UpdateData( TRUE );
	if ( useRandomDelay ) {
		if ( minWnd ) {
			minWnd->EnableWindow( TRUE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( TRUE );
		}
	} else {
		if ( minWnd ) {
			minWnd->EnableWindow( FALSE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( FALSE );
		}
	}
}

void CDialogSoundMiscProps::OnCheckRandomVolume()
{
	CWnd *minWnd = GetDlgItem( IDC_EDIT_MINVOLUME );
	CWnd *maxWnd = GetDlgItem( IDC_EDIT_MAXVOLUME );
	CWnd *minSpin = GetDlgItem( IDC_SPIN_MINVOLUME );
	CWnd *maxSpin = GetDlgItem( IDC_SPIN_MAXVOLUME );

	UpdateData( TRUE );
	if ( useRandomVolume ) {
		if ( minWnd ) {
			minWnd->EnableWindow( TRUE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( TRUE );
		}
		if ( minSpin ) {
			minSpin->EnableWindow( TRUE );
		}
		if ( maxSpin ) {
			maxSpin->EnableWindow( TRUE );
		}
	} else {
		if ( minWnd ) {
			minWnd->EnableWindow( FALSE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( FALSE );
		}
		if ( minSpin ) {
			minSpin->EnableWindow( FALSE );
		}
		if ( maxSpin ) {
			maxSpin->EnableWindow( FALSE );
		}
	}
}

void CDialogSoundMiscProps::OnCheckRandomPosition()
{
	CWnd *minWnd = GetDlgItem( IDC_EDIT_MINRADIUS );
	CWnd *maxWnd = GetDlgItem( IDC_EDIT_MAXRADIUS );

	UpdateData( TRUE );
	if ( useRandomPosition ) {
		if ( minWnd ) {
			minWnd->EnableWindow( TRUE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( TRUE );
		}
	} else {
		if ( minWnd ) {
			minWnd->EnableWindow( FALSE );
		}
		if ( maxWnd ) {
			maxWnd->EnableWindow( FALSE );
		}
	}
}

BOOL CDialogSoundMiscProps::OnInitDialog()
{
	BOOL result = CDialog::OnInitDialog();

	CSpinButtonCtrl *spin = (CSpinButtonCtrl *)GetDlgItem( IDC_SPIN_MINVOLUME );
	if ( spin ) {
		spin->SetRange( -50, 50 );
		CWnd *buddy = GetDlgItem( IDC_EDIT_MINVOLUME );
		if ( buddy ) {
			spin->SetBuddy( buddy );
		}
	}
	spin = (CSpinButtonCtrl *)GetDlgItem( IDC_SPIN_MAXVOLUME );
	if ( spin ) {
		spin->SetRange( -50, 50 );
		CWnd *buddy = GetDlgItem( IDC_EDIT_MAXVOLUME );
		if ( buddy ) {
			spin->SetBuddy( buddy );
		}
	}

	OnCheckRandomDelay();
	OnCheckRandomVolume();
	OnCheckRandomPosition();
	return result;
}

void CDialogSoundMiscProps::OnBtnApply()
{
	idDict dict;
	idList<idEntity*> list;

	list.SetNum( 128 );
	int count = gameEdit->GetSelectedEntities( list.Ptr(), list.Num() );
	list.SetNum( count );
	if ( !count ) {
		return;
	}

	// we might be in either the game or the editor
	idSoundWorld	*sw = soundSystem->GetPlayingSoundWorld();
	if ( sw ) {
		sw->PlayShaderDirectly( "" );
	}

	for ( int i = 0; i < count; i++ ) {
		const idDict *spawnArgs = gameEdit->EntityGetSpawnArgs( list[i] );
		if ( spawnArgs == NULL ) {
			continue;
		}
		const char *name = spawnArgs->GetString( "name" );
		const idDict *mapDict = gameEdit->MapGetEntityDict( name );
		if ( mapDict ) {
			dict = *mapDict;
			Get( &dict );
			gameEdit->MapCopyDictToEntity( name, &dict );
			gameEdit->EntityUpdateChangeableSpawnArgs( list[i], &dict );
		}
	}
}
