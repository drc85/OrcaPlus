// UNIQUE FUNCTIONS

let profilesReady = false;

function SetPrinterSelectionReady(ready) {
    profilesReady = ready;
    const accept = document.getElementById("AcceptBtn");
    accept.setAttribute("aria-disabled", String(!ready));
    accept.style.pointerEvents = ready ? "" : "none";
    accept.style.opacity = ready ? "" : "0.5";
}

function OnPrinterProfilesRendered(response) {
    if (!Array.isArray(response?.model))
        return;
    SetPrinterSelectionReady(response.model.length > 0);
    document.body.inert = false;
    document.body.setAttribute("aria-busy", "false");
    window.wx.postMessage(JSON.stringify({sequence_id:Date.now(), command:"plus_printers_rendered"}));
}

function OnInit()
{
    SetPrinterSelectionReady(false);
    document.body.inert = true;
    document.body.setAttribute("aria-busy", "true");
    try { TranslatePage(); } catch (e) { console.warn(e); }
    let attempts=0;
    function request() {
        if (window.wx && typeof window.wx.postMessage==="function") {
            window.wx.postMessage(JSON.stringify({sequence_id:Date.now(),command:"request_userguide_profile"}));
            return;
        }
        setTimeout(request, ++attempts < 80 ? 100 : 1000);
    }
    request();
}

function CancelSelect()
{
	var tSend={};
	tSend['sequence_id']=Math.round(new Date() / 1000);
	tSend['command']="user_guide_cancel";
	tSend['data']={};
		
	SendWXMessage( JSON.stringify(tSend) );			
}

function ConfirmSelect()
{
    if (!profilesReady)
        return;
    if (OnExitFilter(true) === 0) {
        document.getElementById("NoticeBar").textContent = T("error", "Error");
        document.getElementById("NoticeText").textContent = T("printer_required", "At least one printer must be selected.");
        ShowNotice(1);
        return;
    }
    SendWXMessage(JSON.stringify({
        sequence_id: Math.round(Date.now() / 1000),
        command: "user_guide_finish",
        data: {action: "finish"}
    }));
}

function CheckForNewPrinters()
{
	var tSend={};
	tSend['sequence_id']=Math.round(new Date() / 1000);
	tSend['command']="check_for_new_printers";
	tSend['data']={};

	var button = document.getElementById("CheckNewPrintersBtn");
	if (button) {
		button.style.pointerEvents = "none";
		button.style.opacity = "0.6";
	}

	SendWXMessage( JSON.stringify(tSend) );
}

function CreateNewPrinter()
{
	var tSend={};
	tSend['sequence_id']=Math.round(new Date() / 1000);
	tSend['command']="user_guide_create_printer";
	tSend['data']={};
		
	SendWXMessage( JSON.stringify(tSend) );			
}
