#ifndef __DIALOGSOUNDMISCPROPS_H__
#define __DIALOGSOUNDMISCPROPS_H__

// HUMANHEAD: "Misc Props" of the sound editor, the random delay, volume and position of a speaker

class CDialogSoundMiscProps : public CDialog
{
public:
	CDialogSoundMiscProps(CWnd* pParent = NULL);

	void			Set( const idDict *source );
	void			Get( idDict *source );

	enum { IDD = IDD_DIALOG_SOUND_MISCPROPS };
	bool			useRandomDelay;
	float			minDelay;
	float			maxDelay;
	bool			useRandomVolume;
	int				minVolume;
	int				maxVolume;
	bool			useRandomPosition;
	float			minRadius;
	float			maxRadius;

protected:
	virtual void	DoDataExchange(CDataExchange* pDX);
	virtual BOOL	OnInitDialog();

	afx_msg virtual void OnClose();
	afx_msg void	OnCheckRandomDelay();
	afx_msg void	OnCheckRandomVolume();
	afx_msg void	OnCheckRandomPosition();
	afx_msg void	OnBtnApply();
	DECLARE_MESSAGE_MAP()
};

#endif /* !__DIALOGSOUNDMISCPROPS_H__ */
